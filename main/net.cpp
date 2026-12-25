// =============================================================================
// SYNWAVE - main/net.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "net.hpp"

#include <atomic>
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "link/server_state.hpp"
#include "mbedtls/sha256.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "server_pin.hpp"

namespace synwave::hmi::net {

namespace {

constexpr const char* TAG = "net";
constexpr std::size_t kMaxAnswer = 256 * 1024;  // every reading, or 32 stations with their long addresses
constexpr std::size_t kMaxWaterfall = 1024 * 1024;  // 60 spectra of 1024 levels take less than half of it
constexpr std::uint32_t kPollMs = 1000;
constexpr std::uint32_t kHistoryMs = 10000;
constexpr std::uint32_t kAnalyzerMs = 2000;
constexpr std::uint64_t kWaterfallAgainMs = 60000;  // after an answer too large, before it is asked again
constexpr std::uint32_t kNoticesMs = 5000;
constexpr std::uint32_t kStreamsMs = 1000;  // the streaming stations
constexpr std::uint32_t kEditMs = 3000;     // what is being changed: RDS and the level timetable
constexpr std::uint32_t kLevelsMs = 200;    // and their meters
constexpr std::uint32_t kPanelMs = 10000;       // how often the settings of the server for the screen are asked
constexpr std::uint32_t kOrderShownMs = 15000;  // what was said about an order is forgotten after

std::mutex g_lock;  // guards everything below it
Settings g_settings;
unsigned g_generation = 0;
std::optional<StateReport> g_report;
Details g_detail;
std::uint64_t g_report_ms = 0;
NetMute g_mute = NetMute::None;
Identity g_identity;
std::atomic<bool> g_mute_asked{false};
std::atomic<bool> g_stop_asked{false};
std::atomic<bool> g_renew_asked{false};
std::atomic<bool> g_touch_asked{false};
PanelInfo g_panel;
std::optional<Order> g_order;  // waiting to be sent
int g_order_state = 0;
std::string g_order_why;
std::uint64_t g_order_ms = 0;
RenewNote g_renew_note = RenewNote::None;
std::atomic<int> g_watch{0};
HistoryAsk g_history_ask;
HistoryView g_history;
AnalyzerView g_analyzer;
Notices g_notices;
PowerView g_power;
std::shared_ptr<const edit::RdsDoc> g_rds;
std::shared_ptr<const edit::SourcesDoc> g_sources;
std::shared_ptr<const edit::LevelDoc> g_level;
std::optional<edit::Change> g_edit_order;
int g_edit_write = 0;
edit::Answer g_edit_answer;
StreamsView g_streams;
ChainNetworkView g_chain;
std::optional<NetSettings> g_chain_order;  // waiting
int g_chain_write = 0;
edit::Answer g_chain_answer;
std::optional<std::pair<std::string, std::string>> g_streams_order;  // path and body, waiting
int g_streams_write = 0;
int g_tune_write = 0;
std::optional<std::pair<const char*, std::string>> g_tune_order;  // route and body, waiting
Refusal g_streams_refusal;
struct Write {
    std::string key;
    std::string literal;
    long long generation = -1;
    bool confirm = false;
};
std::optional<Write> g_write;  // waiting to be sent
int g_write_state = 0;
std::string g_write_why;
struct Account {
    int what = 0;  // 1 sign in, 2 set the PIN, 3 sign out
    std::string user;
    std::string password;
    std::string pin;
    std::string code;  // of two-step sign in, only to set the PIN
};
std::optional<Account> g_account;  // waiting to be sent; wiped once it was
AccountNote g_account_note = AccountNote::None;
Session g_session;        // of the person signed in; never saved
Identity g_session_who;   // what the server lets that person do
ListKind g_list_kind = ListKind::None;
std::size_t g_list_offset = 0;
ListState g_list_state = ListState::Idle;
ListPage g_list;
unsigned g_list_turn = 0;  // a new list is read at once
std::optional<std::pair<std::string, std::string>> g_source;  // program and source, waiting

std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); }

pin::Context g_pin;  // the handshake in progress; a request owns it through a Scope

// Only the certificate of the server itself is compared, whoever signed it: the fingerprint is the whole decision.
int verify_pin(void*, mbedtls_x509_crt* certificate, int depth, uint32_t* flags) {
    if (depth != 0) {
        *flags = 0;
        return 0;
    }
    std::uint8_t digest[pin::kDigestBytes];
    if (mbedtls_sha256(certificate->raw.p, certificate->raw.len, digest, 0) != 0 || !g_pin.accept(digest)) {
        return MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
    }
    *flags = 0;
    return 0;
}

// The attach function of ESP-IDF makes the handshake look at the certificate; its check is then replaced by ours.
esp_err_t attach_pin(void* configuration) {
    const esp_err_t attached = esp_crt_bundle_attach(configuration);
    if (attached != ESP_OK) {
        return attached;
    }
    mbedtls_ssl_conf_verify(static_cast<mbedtls_ssl_config*>(configuration), verify_pin, nullptr);
    return ESP_OK;
}

void use_pin(esp_http_client_config_t& config) {
    config.crt_bundle_attach = attach_pin;
    config.skip_cert_common_name_check = true;  // an address of the local network is no name to check
}

// The body of the answer when its status is the wanted one (0: whatever it is), otherwise empty. A redirect is never followed: the token
// goes only to the address that was set, and over HTTPS only to the certificate that was paired. `too_long` says that the answer was left
// out because it is longer than `most`.
std::string ask(const Settings& s, const char* path, const std::string* body, int wanted, std::size_t most = kMaxAnswer,
                bool* too_long = nullptr) {
    const std::string url = server_base(s) + path;
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.method = body == nullptr ? HTTP_METHOD_GET : HTTP_METHOD_POST;
    config.timeout_ms = 2500;
    config.disable_auto_redirect = true;
    std::optional<pin::Context::Scope> scope;
    if (is_https(url)) {
        scope.emplace(g_pin, s.cert_sha256, false);
        use_pin(config);
    }
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        return {};
    }
    const std::string bearer = "Bearer " + s.token;
    esp_http_client_set_header(client, "Authorization", bearer.c_str());
    if (body != nullptr) {
        esp_http_client_set_header(client, "Content-Type", "application/json");
    }
    std::string answer;
    const int length = body == nullptr ? 0 : static_cast<int>(body->size());
    if (esp_http_client_open(client, length) == ESP_OK &&
        (length == 0 || esp_http_client_write(client, body->data(), length) == length) &&
        esp_http_client_fetch_headers(client) >= 0 && (esp_http_client_get_status_code(client) == wanted || wanted == 0)) {
        char chunk[1024];
        int got = 0;
        while ((got = esp_http_client_read(client, chunk, sizeof chunk)) > 0 && answer.size() < most) {
            answer.append(chunk, static_cast<std::size_t>(got));
        }
        if (too_long != nullptr) {
            *too_long = got > 0;
        }
        if (got != 0 || !esp_http_client_is_complete_data_received(client)) {
            answer.clear();  // cut or too long
        }
    }
    esp_http_client_cleanup(client);
    return answer;
}

std::string new_command_id() {
    char text[40];
    std::snprintf(text, sizeof text, "hmi-%08x%08x%08x", static_cast<unsigned>(esp_random()),
                  static_cast<unsigned>(esp_random()), static_cast<unsigned>(esp_random()));
    return text;
}

void wipe(std::string& secret) {
    for (char& c : secret) {
        c = 0;
    }
    secret.clear();
}

// The server with the token of the person signed in in place of that of the screen.
Settings as_person(Settings s, const Session& session) {
    if (!session.token.empty()) {
        s.token = session.token;
    }
    return s;
}

void drop_session_locked() {
    wipe(g_session.token);
    g_session = Session();
    g_session_who = Identity();
}

// Signing in, out, and setting a PIN (with the one-time code of a person with two-step sign in). A password or a PIN stays in memory only until it is sent.
void account(const Settings& s, Account& order, unsigned generation) {
    AccountNote note = AccountNote::Failed;
    Session session;
    Identity who;
    if (order.what == 3) {
        const std::lock_guard<std::mutex> lock(g_lock);
        session = g_session;
    }
    if (order.what == 3) {
        const std::string none = "{}";
        if (!session.token.empty()) {
            ask(as_person(s, session), "/api/auth/logout", &none, 0);
        }
        session = Session();
        note = AccountNote::None;
    } else if (order.what == 1) {
        std::string body = pin_login_body(order.user, order.pin);
        const std::string answer = ask(s, "/api/auth/pin-login", &body, 0);
        wipe(body);
        session = parse_session(answer);
        if (!session.token.empty()) {
            who = parse_identity(ask(as_person(s, session), "/api/v1/me", nullptr, 200));
            note = AccountNote::None;
        } else {
            note = account_note(answer);
        }
    } else {
        std::string body = password_login_body(order.user, order.password, order.code);
        const std::string answer = ask(s, "/api/auth/login", &body, 0);
        wipe(body);
        const Session once = parse_session(answer);
        if (!once.token.empty()) {
            std::string change = set_pin_body(order.password, order.pin);
            const std::string set = ask(as_person(s, once), "/api/auth/pin", &change, 0);
            wipe(change);
            const auto doc = json::parse(set);
            note = doc && doc->string_at("status") == "ok" ? AccountNote::Saved : account_note(set);
            const std::string none = "{}";
            ask(as_person(s, once), "/api/auth/logout", &none, 0);
        } else {
            note = account_note(answer);
        }
    }
    wipe(order.password);
    wipe(order.pin);
    wipe(order.code);
    const std::lock_guard<std::mutex> lock(g_lock);
    if (generation != g_generation) {
        return;
    }
    g_account_note = note;
    if (order.what != 2) {
        drop_session_locked();
        if (!session.token.empty() && !who.actor.empty()) {
            g_session = session;
            g_session_who = who;
        }
    }
}

// What only the open page shows, each at its own pace: history, analyzer, programme and RDS.
struct Extra {
    int watched = 0;
    unsigned generation = 0;
    HistoryAsk asked;
    std::uint64_t at = 0;
};

void read_extra(const Settings& s, unsigned generation, int watched, const std::string& server_time, Extra& last) {
    HistoryAsk ask_for;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        ask_for = g_history_ask;
    }
    const std::uint32_t every = watched == 4 ? kHistoryMs : (watched == 7 || watched == 9 ? kNoticesMs : (watched == 8 || watched == 12 ? kStreamsMs : (watched >= 10 ? kEditMs : kAnalyzerMs)));
    const std::uint64_t now = now_ms();
    if (watched < 4 || (watched == last.watched && generation == last.generation && (watched != 4 || ask_for == last.asked) &&
                        now - last.at < every)) {
        return;
    }
    last = {watched, generation, ask_for, now};
    if (watched == 4) {
        const std::string path = history_path(ask_for, server_time);
        if (path.empty()) {
            last.at = 0;  // the time of the server is not known yet
            return;
        }
        HistoryView view = parse_history(ask(s, path.c_str(), nullptr, 200), ask_for);
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_history = std::move(view);
        }
    } else if (watched == 9) {
        PowerView power = parse_power(ask(s, "/api/power/timetable", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_power = std::move(power);
        }
    } else if (watched == 7) {
        const std::string programme = ask(s, "/api/v1/programme", nullptr, 200);
        const std::string preview = ask(s, "/api/v1/programme/preview", nullptr, 200);
        Notices notices = parse_notices(programme, preview, ask(s, "/api/v1/rds", nullptr, 200));
        StreamsView streams = parse_streams(ask(s, "/api/stations", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_notices = std::move(notices);
            g_streams = std::move(streams);
        }
    } else if (watched == 10 || watched == 11) {
        auto level = std::make_shared<const edit::LevelDoc>(edit::parse_level(ask(s, "/api/power/timetable", nullptr, 200)));
        std::shared_ptr<const edit::RdsDoc> rds;
        std::shared_ptr<const edit::SourcesDoc> sources;
        if (watched == 10) {
            rds = std::make_shared<const edit::RdsDoc>(edit::parse_rds(ask(s, "/api/v1/rds", nullptr, 200)));
            sources = std::make_shared<const edit::SourcesDoc>(edit::parse_sources(ask(s, "/api/rds/sources", nullptr, 200)));
        }
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_level = std::move(level);
            if (watched == 10) {
                g_rds = std::move(rds);
                g_sources = std::move(sources);
            }
        }
    } else if (watched == 12) {
        const std::string multiplex = ask(s, "/api/v1/dab/multiplex", nullptr, 200);
        ChainNetworkView chain = parse_chain_network(multiplex, ask(s, "/api/v1/telemetry/dab", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_chain = std::move(chain);
        }
    } else if (watched == 8) {
        StreamsView streams = parse_streams(ask(s, "/api/stations", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_streams = std::move(streams);
        }
    } else {
        const bool dab = watched == 6;
        const std::string summary = ask(s, "/api/v1/analyzer", nullptr, 200);
        const std::string spectrum = ask(s, "/api/v1/analyzer/spectrum", nullptr, 200);
        const std::string figures = ask(s, dab ? "/api/v1/analyzer/dab" : "/api/v1/analyzer/fm", nullptr, 200);
        const std::string alarms = ask(s, rf::kAlarmsPath, nullptr, 200);
        AnalyzerView view = parse_analyzer(summary, spectrum, figures, dab, alarms);
        if (view.has_reading) {
            // half a megabyte: asked for only when the analyzer has measured another block
            {
                const std::lock_guard<std::mutex> lock(g_lock);
                if (generation == g_generation && g_analyzer.waterfall.sequence == view.sequence) {
                    view.waterfall = g_analyzer.waterfall;
                }
            }
            // an answer too large is not downloaded again at once: only an older server gives one
            static std::uint64_t refused_ms = 0;
            static unsigned refused_generation = 0;
            if (view.waterfall.rows == 0 && refused_ms != 0 && refused_generation == generation && now_ms() - refused_ms < kWaterfallAgainMs) {
                view.waterfall.too_large = true;
            } else if (view.waterfall.rows == 0) {
                // already cut to what the screen draws; an older server ignores this and answers whole
                const std::string path = "/api/v1/analyzer/waterfall?rows=" + std::to_string(kWaterfallRows) +
                                         "&cols=" + std::to_string(kWaterfallCols);
                bool too_long = false;
                view.waterfall = parse_waterfall(ask(s, path.c_str(), nullptr, 200, kMaxWaterfall, &too_long));
                view.waterfall.too_large = view.waterfall.too_large || too_long;
                refused_ms = view.waterfall.too_large ? now_ms() : 0;
                refused_generation = generation;
            }
        }
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_analyzer = std::move(view);
        }
    }
}

void run(void*) {
    Extra extra;
    unsigned seen = 0;
    unsigned listed = 0;
    std::string server_time;
    // the version of the server: asked again only when it can have changed
    std::string version;
    std::string version_of;
    std::uint64_t last_poll = 0;
    int watched_last = 0;
    unsigned panel_of = 0;
    std::uint64_t panel_ms = 0;
    std::uint64_t levels_at = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(50));
        Settings s;
        Identity who;
        unsigned generation = 0;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            s = g_settings;
            who = g_identity;
            generation = g_generation;
        }
        if (!server_usable(s)) {
            g_mute_asked = false;
            g_stop_asked = false;
            g_renew_asked = false;
            continue;
        }
        // stopping only takes away, so it is sent whatever the data source of the state
        if (g_stop_asked.exchange(false)) {
            const std::string body = stop_command(new_command_id(), who.actor, server_time);
            const bool taken = !who.actor.empty() && !ask(s, "/api/v1/transmitter/stop", &body, 202).empty();
            const std::lock_guard<std::mutex> lock(g_lock);
            g_mute = taken ? NetMute::Pending : NetMute::Failed;
            last_poll = 0;
            continue;
        }
        if (g_mute_asked.exchange(false) && s.source == Source::Network) {
            const std::string body = mute_command(new_command_id(), who.actor, server_time);
            const bool taken = !who.actor.empty() && !ask(s, "/api/v1/rf/inhibit", &body, 202).empty();
            const std::lock_guard<std::mutex> lock(g_lock);
            g_mute = taken ? NetMute::Pending : NetMute::Failed;
            last_poll = 0;
            continue;
        }
        if (g_renew_asked.exchange(false) && s.source == Source::Network) {
            RenewNote note = RenewNote::Refused;
            Session session;
            std::string actor = who.actor;
            bool allowed = false;
            {
                const std::lock_guard<std::mutex> lock(g_lock);
                session = g_session;
                if (!session.token.empty()) {
                    actor = g_session_who.actor;
                }
                allowed = !session.token.empty() || !g_panel.needs_person();
            }
            if (allowed && !actor.empty()) {
                const std::string body = holdover_command(new_command_id(), actor, server_time);
                note = renew_note(ask(as_person(s, session), "/api/v1/clock/holdover/renew", &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_renew_note = note;
            }
            last_poll = 0;
            continue;
        }
        std::optional<Order> air;
        std::optional<Account> login;
        std::optional<std::pair<std::string, std::string>> source;
        Session session;
        Identity person;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            air.swap(g_order);
            login.swap(g_account);
            source.swap(g_source);
            session = g_session;
            person = g_session_who;
        }
        // what a person changes is sent as that person, so that the server decides what they may
        const Settings writer = as_person(s, session);
        const std::string& actor = session.token.empty() ? who.actor : person.actor;
        if (g_touch_asked.exchange(false) && !session.token.empty()) {
            const std::string none = "{}";
            ask(writer, "/api/auth/pin-touch", &none, 0);
        }
        if (air) {
            WriteResult result;
            const std::string path = order_path(*air);
            if (!session.token.empty() && !path.empty()) {
                const std::string body = order_body(*air, new_command_id(), actor, server_time);
                result = parse_write(ask(writer, path.c_str(), &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_order_state = result.done ? 2 : 3;
                g_order_why = result.why;
                g_order_ms = now_ms();
            }
            last_poll = 0;
            continue;
        }
        // what a person changes needs that person when the server says so
        bool need_person = false;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            need_person = g_panel.needs_person() && session.token.empty();
        }
        std::optional<std::pair<std::string, std::string>> change;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            change.swap(g_streams_order);
        }
        if (change) {
            Refusal result;
            if (!need_person && !actor.empty() && stations_path(change->first)) {
                result = parse_refusal(ask(writer, change->first.c_str(), &change->second, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_streams_write = result.done ? 2 : 3;
                g_streams_refusal = result;
            }
            extra.at = 0;  // the multiplex is read again at once
            continue;
        }
        std::optional<NetSettings> network;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            network.swap(g_chain_order);
        }
        if (network) {
            edit::Answer result;
            if (!need_person && !actor.empty()) {
                const std::string body = chain_network_body(*network, new_command_id(), actor, server_time);
                result = edit::parse_answer(ask(writer, "/api/v1/dab/multiplex", &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_chain_write = result.done ? 2 : 3;
                g_chain_answer = result;
            }
            extra.at = 0;  // what became of it is read at once
            continue;
        }
        std::optional<edit::Change> edited;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            edited.swap(g_edit_order);
        }
        if (edited) {
            edit::Answer result;
            if (!need_person && !actor.empty()) {
                const std::string body = edit::body_of(*edited, new_command_id(), actor, server_time);
                result = edit::parse_answer(ask(writer, edit::path_of(edited->target), &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_edit_write = result.done ? 2 : 3;
                g_edit_answer = result;
            }
            extra.at = 0;  // what was changed is read again at once
            continue;
        }
        std::optional<std::pair<const char*, std::string>> tuning;  // route and body
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            tuning.swap(g_tune_order);
        }
        if (tuning) {
            Refusal result;
            if (!need_person && !actor.empty()) {
                result = parse_refusal(ask(writer, tuning->first, &tuning->second, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_tune_write = result.done ? 2 : 3;
            }
            extra.at = 0;  // the analyzer is read again at once
            continue;
        }
        if (login) {
            account(s, *login, generation);
            last_poll = 0;
            continue;
        }
        if (source) {
            WriteResult result;
            if (!need_person && !actor.empty() && path_word(source->first) && path_word(source->second)) {
                const std::string body = source_command(new_command_id(), actor, server_time, source->first, source->second);
                const std::string path = "/api/v1/programs/" + source->first + "/source";
                result = parse_write(ask(writer, path.c_str(), &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_write_state = result.done ? 2 : 3;
                g_write_why = result.why;
                ++g_list_turn;
            }
            continue;
        }
        std::optional<Write> order;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            order.swap(g_write);
        }
        if (order) {
            WriteResult result;
            if (!need_person && !actor.empty()) {
                const std::string body = settings_command(new_command_id(), actor, server_time, order->generation,
                                                          order->key, order->literal, order->confirm);
                const char* path = order->key.empty() ? "/api/v1/settings/rollback" : "/api/v1/settings";
                result = parse_write(ask(writer, path, &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_write_state = result.done ? 2 : 3;
                g_write_why = result.why;
            }
            last_poll = 0;
            continue;
        }
        const std::uint64_t asked = now_ms();
        const int watched = g_watch;
        ListKind kind = ListKind::None;
        std::size_t offset = 0;
        unsigned turn = 0;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            kind = g_list_kind;
            offset = g_list_offset;
            turn = g_list_turn;
        }
        if (!who.actor.empty() && !who.audit_only()) {
            read_extra(s, generation, watched, server_time, extra);
            // the meters, much faster than the rest
            bool meters = false;
            {
                const std::lock_guard<std::mutex> lock(g_lock);
                meters = g_streams.switches.levels;  // the server may have turned the fast meters off
            }
            if (watched == 8 && meters && asked - levels_at >= kLevelsMs) {
                levels_at = asked;
                const std::string body = ask(s, "/api/stations/levels", nullptr, 200);
                const std::lock_guard<std::mutex> lock(g_lock);
                if (generation == g_generation) {
                    apply_levels(body, g_streams);
                }
            }
        }
        if (generation == seen && watched == watched_last && turn == listed && asked - last_poll < kPollMs) {
            continue;
        }
        listed = turn;
        // a session that has ended (time, password changed) is forgotten
        if (!session.token.empty()) {
            const Identity still = parse_identity(ask(writer, "/api/v1/me", nullptr, 200));
            const std::lock_guard<std::mutex> lock(g_lock);
            if (g_session.token == session.token) {
                if (still.actor.empty()) {
                    drop_session_locked();
                } else {
                    g_session_who = still;
                }
            }
        }
        if (kind != ListKind::None) {
            std::optional<ListPage> page = page_from_server(kind, ask(s, path_of(kind), nullptr, 200), offset, kScreenRows);
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation && turn == g_list_turn) {
                g_list_state = page ? ListState::Ready : ListState::Unavailable;
                g_list = page ? std::move(*page) : ListPage();
            }
        }
        seen = generation;
        watched_last = watched;
        last_poll = asked;
        if (who.actor.empty()) {
            who = parse_identity(ask(s, "/api/v1/me", nullptr, 200));
        }
        if (generation != panel_of || asked - panel_ms >= kPanelMs) {
            const PanelInfo panel = parse_panel_info(ask(s, "/api/auth/panel", nullptr, 0));
            // without an answer what was known stays, and it is asked again at once
            if (panel.known) {
                panel_of = generation;
                panel_ms = asked;
                const std::lock_guard<std::mutex> lock(g_lock);
                if (generation == g_generation) {
                    g_panel = panel;
                }
            }
        }
        if (who.audit_only()) {
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_identity = who;
                g_report.reset();
                g_detail = Details();
                g_mute = NetMute::None;
            }
            continue;
        }
        const std::string system = ask(s, "/api/v1/system", nullptr, 200);
        const std::string telemetry = system.empty() ? std::string() : ask(s, "/api/v1/telemetry", nullptr, 200);
        const std::string alarms = telemetry.empty() ? std::string() : ask(s, "/api/v1/alarms", nullptr, 200);
        if (!system.empty()) {
            server_time = answer_time(system);
        }
        if (!alarms.empty()) {
            // the server and its start
            const std::string key = std::to_string(generation) + "/" + configuration_of(system);
            if (key != version_of) {
                version = parse_server_version(ask(s, "/api/info", nullptr, 200));
                version_of = version.empty() ? std::string() : key;
            }
        }
        const std::string fm = watched == 1 && !alarms.empty() ? ask(s, "/api/v1/telemetry/fm", nullptr, 200) : std::string();
        const std::string dab = (watched == 2 || watched == 12) && !alarms.empty() ? ask(s, "/api/v1/telemetry/dab", nullptr, 200) : std::string();
        Details detail = parse_details(system, telemetry, alarms, fm, dab);
        if ((watched == 3 || watched == 11 || watched == 13) && !alarms.empty()) {
            detail.equipment = parse_settings(ask(s, "/api/v1/settings", nullptr, 200));
        }
        if (watched == 13 && !alarms.empty()) {
            detail.outputs = parse_outputs(ask(s, "/api/v1/outputs", nullptr, 200));
        }
        detail.server_version = version;
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation != g_generation) {
            continue;  // the settings changed while asking: the answer is of another server
        }
        g_identity = who;
        if (alarms.empty()) {
            g_report.reset();
            g_detail = Details();
            if (g_mute == NetMute::Pending || g_mute == NetMute::Confirmed) {
                g_mute = NetMute::Unconfirmed;
            }
            ESP_LOGD(TAG, "no answer from the server");
            continue;
        }
        g_report = report_from_server(system, telemetry, alarms);
        g_detail = std::move(detail);
        g_report_ms = asked;  // the age counts from before the question
        const NetMute told = parse_mute_request(system);
        if (told != NetMute::None || g_mute != NetMute::Failed) {
            g_mute = told;
        }
    }
}

}  // namespace

void configure(const Settings& settings) {
    const std::lock_guard<std::mutex> lock(g_lock);
    const bool other = settings.server_url != g_settings.server_url || settings.token != g_settings.token ||
                       settings.source != g_settings.source || settings.allow_plain_http != g_settings.allow_plain_http ||
                       settings.cert_sha256 != g_settings.cert_sha256;
    g_settings = settings;
    if (other) {
        ++g_generation;
        g_identity = Identity();
        g_report.reset();
        g_detail = Details();
        g_mute = NetMute::None;
        g_renew_note = RenewNote::None;
        g_panel = PanelInfo();
        g_history = HistoryView();
        g_analyzer = AnalyzerView();
        g_notices = Notices();
        g_power = PowerView();
        g_rds.reset();
        g_sources.reset();
        g_level.reset();
        g_edit_order.reset();
        g_edit_write = 0;
        g_edit_answer = edit::Answer();
        g_streams = StreamsView();
        g_chain = ChainNetworkView();
        g_chain_order.reset();
        g_chain_write = 0;
        g_chain_answer = edit::Answer();
        g_streams_order.reset();
        g_streams_write = 0;
        g_tune_write = 0;
        g_tune_order.reset();
        g_streams_refusal = Refusal();
        g_order.reset();
        g_order_state = 0;
        g_order_why.clear();
        g_write.reset();
        g_write_state = 0;
        g_write_why.clear();
        // another server or another source: nobody stays signed in
        drop_session_locked();
        g_account.reset();
        g_account_note = AccountNote::None;
        g_source.reset();
        g_list = ListPage();
        g_list_state = g_list_kind == ListKind::None ? ListState::Idle : ListState::Waiting;
        ++g_list_turn;
    }
}

void open_list(ListKind kind, std::size_t offset) {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_list_kind = kind;
    g_list_offset = offset;
    g_list = ListPage();
    g_list_state = kind == ListKind::None ? ListState::Idle : ListState::Waiting;
    ++g_list_turn;
}

void change(const edit::Change& wanted) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_edit_write == 1) {
        return;
    }
    g_edit_order = wanted;
    g_edit_write = 1;
    g_edit_answer = edit::Answer();
}

void stations(const std::string& path, const std::string& body) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_streams_write == 1) {
        return;
    }
    g_streams_order = std::make_pair(path, body);
    g_streams_write = 1;
    g_streams_refusal = Refusal();
}

void chain_network(const NetSettings& wanted) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_chain_write == 1) {
        return;
    }
    g_chain_order = wanted;
    g_chain_write = 1;
    g_chain_answer = edit::Answer();
}

namespace {

void analyzer_order(const char* path, const std::string& body) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_tune_write == 1 || body.empty()) {
        return;
    }
    g_tune_order = std::make_pair(path, body);
    g_tune_write = 1;
}

}  // namespace

void tune(const std::string& body) { analyzer_order("/api/analyzer/tuning", body); }

void analyzer(const std::string& path, const std::string& body) {
    // only the two routes of the analyzer: nothing else can be asked for this way
    if (path == rf::kAlarmsPath || path == rf::kOptionsPath) {
        analyzer_order(path == rf::kAlarmsPath ? rf::kAlarmsPath : rf::kOptionsPath, body);
    }
}

void select_source(const std::string& program, const std::string& source) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_write_state == 1) {
        return;
    }
    g_source = std::make_pair(program, source);
    g_write_state = 1;
    g_write_why.clear();
}

namespace {

// A PIN and a password only travel over HTTPS to the paired certificate.
void queue_account(Account order) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (!server_usable(g_settings) || !is_https(g_settings.server_url)) {
        return;
    }
    g_account_note = order.what == 3 ? AccountNote::None : AccountNote::Busy;
    g_account = std::move(order);
}

}  // namespace

void sign_in(const std::string& user, const std::string& pin) { queue_account({1, user, {}, pin, {}}); }

void set_pin(const std::string& user, const std::string& password, const std::string& pin, const std::string& code) {
    queue_account({2, user, password, pin, code});
}

void sign_out() { queue_account({3, {}, {}, {}, {}}); }

void start(const Settings& settings) {
    configure(settings);
    xTaskCreate(run, "server", 10240, nullptr, 5, nullptr);
}

void mute() { g_mute_asked = true; }

void stop() { g_stop_asked = true; }

void order(const Order& order) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_session.token.empty() || g_order_state == 1) {
        return;
    }
    g_order = order;
    g_order_state = 1;
    g_order_why.clear();
}

void touch() { g_touch_asked = true; }

void renew_holdover() {
    g_renew_asked = true;
    const std::lock_guard<std::mutex> lock(g_lock);
    g_renew_note = RenewNote::None;
}

void watch(int what) {
    if (g_watch.exchange(what) != what) {
        const std::lock_guard<std::mutex> lock(g_lock);
        g_renew_note = RenewNote::None;
        if (g_write_state != 1) {
            g_write_state = 0;  // what was said about a change is not kept for the next visit
            g_write_why.clear();
        }
    }
}

void history(const HistoryAsk& ask_for) {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_history_ask = ask_for;
}

void write(const std::string& key, const std::string& literal, long long generation, bool confirm) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (generation < 0 || g_write_state == 1) {
        return;
    }
    g_write = Write{key, literal, generation, confirm};
    g_write_state = 1;
    g_write_why.clear();
}

std::string read_fingerprint(const std::string& server_url) {
    if (!valid_server_url(server_url) || !is_https(server_url)) {
        return {};
    }
    Settings s;
    s.server_url = server_url;
    const std::string url = server_base(s) + "/api/health";
    pin::Context::Scope scope(g_pin, {}, true);
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = 2500;
    config.disable_auto_redirect = true;
    use_pin(config);
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        return {};
    }
    esp_http_client_perform(client);  // the answer does not matter, the handshake did what was needed
    esp_http_client_cleanup(client);
    return scope.seen();
}

Snapshot snapshot(std::uint64_t now) {
    const std::lock_guard<std::mutex> lock(g_lock);
    Snapshot out;
    const std::uint64_t elapsed = g_report && now > g_report_ms ? now - g_report_ms : 0;
    out.linked = g_report.has_value() && elapsed <= kStaleAfterMs;
    out.state = panel_state(g_report, elapsed);
    out.mute = g_mute;
    out.may_mute = server_usable(g_settings) && g_identity.may_mute;
    out.audit_only = server_usable(g_settings) && g_identity.audit_only();
    out.may_configure = server_usable(g_settings) && g_identity.may_configure;
    out.may_change = server_usable(g_settings) && g_identity.may_change;
    out.may_programme = server_usable(g_settings) && g_identity.may_programme;
    out.may_arm = server_usable(g_settings) && g_identity.may_arm;
    out.renew_note = g_renew_note;
    const bool set_up = server_usable(g_settings);
    out.pin_mode = set_up && g_panel.needs_person();
    out.air_on = set_up && g_panel.arm;
    out.idle_s = g_panel.idle_s;
    out.commissioned = set_up ? g_panel.commissioned : -1;
    if (out.pin_mode) {
        out.may_configure = false;
        out.may_change = false;
        out.may_programme = false;
        out.may_arm = false;
    }
    if (!g_session.token.empty()) {
        out.user = g_session_who.actor;
        out.may_configure = g_session_who.may_configure;
        out.may_change = g_session_who.may_change;
        out.may_programme = g_session_who.may_programme;
        out.may_arm = g_session_who.may_arm;
        out.may_air = g_session_who.may_arm && g_session_who.may_transmit;
        out.may_ack = g_session_who.may_ack;
        out.may_clear = g_session_who.may_clear;
    }
    out.order = g_order_state == 1 || now - g_order_ms < kOrderShownMs ? g_order_state : 0;
    out.order_why = g_order_why;
    out.account = g_account_note;
    out.list_state = g_list_state;
    out.list = g_list;
    out.write = g_write_state;
    out.streams_write = g_streams_write;
    out.chain_write = g_chain_write;
    out.chain_answer = g_chain_answer;
    out.tune_write = g_tune_write;
    out.edit_write = g_edit_write;
    out.edit_answer = g_edit_answer;
    out.streams_code = g_streams_refusal.code;
    out.streams_field = g_streams_refusal.field;
    out.write_why = g_write_why;
    if (out.linked) {
        out.detail = g_detail;
        out.history = g_history;
        out.analyzer = g_analyzer;
        out.notices = g_notices;
        out.power = g_power;
        out.rds = g_rds;
        out.sources = g_sources;
        out.level = g_level;
        out.streams = g_streams;
        out.chain_network = g_chain;
    }
    return out;
}

}  // namespace synwave::hmi::net
