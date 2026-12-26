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
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "link/server_state.hpp"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "mbedtls/sha256.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "ping/ping_sock.h"
#include "server_pin.hpp"
#include "wifi.h"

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
constexpr std::uint32_t kProcessorMeterMs = 500;  // the meters of the audio processor
constexpr std::uint32_t kEditMs = 3000;     // what is being changed: RDS and the level timetable
constexpr std::uint32_t kLevelsMs = 200;    // and their meters
constexpr std::uint32_t kDiagnoseMs = 5000;     // how often the way to a silent server is looked at
constexpr std::uint32_t kPanelMs = 10000;       // how often the settings of the server for the screen are asked
constexpr std::uint64_t kEquipmentMs = 30000;  // the profile changes only in the factory
constexpr std::uint32_t kOrderShownMs = 15000;  // what was said about an order is forgotten after

std::mutex g_lock;  // guards everything below it
Settings g_settings;
unsigned g_generation = 0;
std::optional<StateReport> g_report;
Details g_detail;
int g_modes = -1;  // with g_detail
std::shared_ptr<const FactoryProfile> g_equipment;
std::uint64_t g_report_ms = 0;
LastAsk g_last_ask;          // how the last question for the state ended
int g_gateway_answers = -1;  // to a ping, asked only while the server is silent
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
ReceptionView g_reception;
CalibrationView g_calibration;
ProgramsView g_programs;
int g_rds_profile = 3;                // shown until the server says otherwise
bool g_profile_kept = false;          // the server did not take the profile chosen here: it holds until another one is chosen
std::optional<int> g_profile_order;  // waiting
EwsView g_ews;
std::optional<bool> g_ews_order;  // start or end, waiting
int g_ews_write = 0;
std::string g_ews_why;
PreflightView g_preflight;
ClockView g_clock;
std::shared_ptr<const std::vector<std::string>> g_zones;
std::optional<std::string> g_clock_order;  // the parameters of a change, waiting
int g_clock_write = 0;
ProcessorView g_processor;
std::string g_processor_unit = "fm:1";
AudioView g_audio;
std::string g_audio_source;
std::optional<std::pair<std::string, std::string>> g_processor_order;  // path and body, waiting
int g_processor_write = 0;
std::string g_processor_code;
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

usb::Channel g_api;  // the pages over the USB link (locked inside)

bool can_ask(const Settings& s) { return s.source == Source::Usb ? g_api.now().pages() : server_usable(s); }

// The settings a request is made with: over USB the screen has no server, token or certificate of its own.
Settings effective(Settings s) {
    if (s.source == Source::Usb) {
        s.server_url.clear();
        s.token.clear();
        s.cert_sha256.clear();
        s.allow_plain_http = false;
    }
    return s;
}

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

// Where the server is, taken from its address: the port is that of the scheme when none is written.
std::pair<std::string, std::string> host_port(const Settings& s) {
    const std::string base = server_base(s);
    const std::string host(host_of(base));
    const std::size_t after = base.find(host, base.find("://") + 3) + host.size();
    const std::string port = after < base.size() && base[after] == ':' ? base.substr(after + 1) : (is_https(base) ? "443" : "80");
    return {host, port};
}

// Looks at the way to a server that did not answer: its name first, then whether it takes a connection.
Reached probe(const Settings& s) {
    const auto [host, port] = host_port(s);
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &found) != 0 || found == nullptr) {
        return Reached::NameFailed;
    }
    bool open = false;
    const int fd = socket(found->ai_family, found->ai_socktype, 0);
    if (fd >= 0) {
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
        if (connect(fd, found->ai_addr, found->ai_addrlen) == 0) {
            open = true;
        } else if (errno == EINPROGRESS) {
            fd_set writable;
            FD_ZERO(&writable);
            FD_SET(fd, &writable);
            timeval limit = {1, 500000};
            int error = 0;
            socklen_t size = sizeof error;
            open = select(fd + 1, nullptr, &writable, nullptr, &limit) == 1 &&
                   getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && error == 0;
        }
        close(fd);
    }
    freeaddrinfo(found);
    // a connection that opens and still gives no answer over HTTPS failed in the handshake
    return open && is_https(s.server_url) ? Reached::TlsFailed : Reached::ConnectFailed;
}

void ping_done(esp_ping_handle_t, void* done) { xSemaphoreGive(static_cast<SemaphoreHandle_t>(done)); }

// Whether the router of the network answers: 1 yes, 0 no, -1 there is none to ask or it could not be tried.
int ping_gateway() {
    esp_netif_t* netif = esp_netif_get_default_netif();
    esp_netif_ip_info_t info = {};
    if (netif == nullptr || esp_netif_get_ip_info(netif, &info) != ESP_OK || info.gw.addr == 0) {
        return -1;
    }
    static SemaphoreHandle_t done = xSemaphoreCreateBinary();
    esp_ping_config_t config = ESP_PING_DEFAULT_CONFIG();
    config.target_addr.type = IPADDR_TYPE_V4;
    config.target_addr.u_addr.ip4.addr = info.gw.addr;
    config.count = 3;
    config.interval_ms = 200;
    config.timeout_ms = 700;
    esp_ping_callbacks_t calls = {};
    calls.cb_args = done;
    calls.on_ping_end = ping_done;
    esp_ping_handle_t session = nullptr;
    if (done == nullptr || esp_ping_new_session(&config, &calls, &session) != ESP_OK) {
        return -1;
    }
    xSemaphoreTake(done, 0);
    std::uint32_t replies = 0;
    const bool ran = esp_ping_start(session) == ESP_OK && xSemaphoreTake(done, pdMS_TO_TICKS(4000)) == pdTRUE &&
                     esp_ping_get_profile(session, ESP_PING_PROF_REPLY, &replies, sizeof replies) == ESP_OK;
    esp_ping_stop(session);
    esp_ping_delete_session(session);
    return ran ? (replies > 0 ? 1 : 0) : -1;
}

// What the screen sees of its own network: the interface that carries the traffic, cable first.
LinkFacts facts_of_network() {
    LinkFacts facts;
    esp_netif_t* netif = esp_netif_get_default_netif();
    esp_netif_ip_info_t info = {};
    if (netif != nullptr && esp_netif_get_ip_info(netif, &info) == ESP_OK && info.ip.addr != 0) {
        const auto text = [](const esp_ip4_addr_t& address) {
            char out[16];
            std::snprintf(out, sizeof out, IPSTR, IP2STR(&address));
            return std::string(out);
        };
        facts.address = text(info.ip);
        facts.netmask = text(info.netmask);
        facts.gateway = text(info.gw);
    }
    switch (wave_wifi_state()) {
        case WAVE_WIFI_JOINED: facts.radio = Radio::Joined; break;
        case WAVE_WIFI_NOT_FOUND: facts.radio = Radio::NotFound; break;
        case WAVE_WIFI_REFUSED: facts.radio = Radio::Refused; break;
        default: facts.radio = Radio::Joining; break;
    }
    return facts;
}

// As `ask`, over the USB link: the computer passes the request to the server, with its own token where nobody is
// signed in on the screen.
std::string ask_usb(const Settings& s, const char* path, const std::string* body, int wanted, std::size_t most, bool* too_long,
                    LastAsk* outcome) {
    const std::string bearer = s.token.empty() ? std::string() : "Bearer " + s.token;
    const std::uint32_t id = g_api.request(body == nullptr ? "GET" : "POST", path, bearer,
                                           body == nullptr ? std::string_view() : std::string_view(*body), most, now_ms());
    usb::Reply reply;
    while (id != 0 && !g_api.take(id, now_ms(), reply)) {
        vTaskDelay(1);
    }
    if (too_long != nullptr) {
        *too_long = reply.too_long || reply.error == "too_large";
    }
    if (outcome != nullptr) {
        *outcome = reply.status != 0 ? LastAsk{Reached::Status, reply.status} : LastAsk{Reached::ConnectFailed, 0};
        if (reply.too_long) {
            outcome->reached = Reached::Unreadable;
        }
    }
    const bool taken = reply.status != 0 && !reply.too_long && (wanted == 0 || reply.status == wanted);
    return taken ? std::move(reply.body) : std::string();
}

// The body of the answer when its status is the wanted one (0: whatever it is), otherwise empty. A redirect is never followed: the token
// goes only to the address that was set, and over HTTPS only to the certificate that was paired. `too_long` says that the answer was left
// out because it is longer than `most`.
std::string ask(const Settings& s, const char* path, const std::string* body, int wanted, std::size_t most = kMaxAnswer,
                bool* too_long = nullptr, LastAsk* outcome = nullptr) {
    if (s.source == Source::Usb) {
        return ask_usb(s, path, body, wanted, most, too_long, outcome);
    }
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
    LastAsk ended;
    const std::string bearer = "Bearer " + s.token;
    esp_http_client_set_header(client, "Authorization", bearer.c_str());
    if (body != nullptr) {
        esp_http_client_set_header(client, "Content-Type", "application/json");
    }
    std::string answer;
    const int length = body == nullptr ? 0 : static_cast<int>(body->size());
    const bool heard = esp_http_client_open(client, length) == ESP_OK &&
                       (length == 0 || esp_http_client_write(client, body->data(), length) == length) &&
                       esp_http_client_fetch_headers(client) >= 0;
    if (heard) {
        ended = {Reached::Status, esp_http_client_get_status_code(client)};
    }
    if (heard && (ended.status == wanted || wanted == 0)) {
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
            ended.reached = Reached::Unreadable;
        }
    }
    esp_http_client_cleanup(client);
    if (outcome != nullptr) {
        if (!heard) {
            const bool other_certificate = scope && !scope->seen().empty() && scope->seen() != s.cert_sha256;
            ended = {other_certificate ? Reached::CertMismatch : probe(s), 0};
        }
        *outcome = ended;
    }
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

void forget_locked();  // below, with configure()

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
    const std::uint32_t every = watched == 4 ? kHistoryMs : (watched == 7 || watched == 9 ? kNoticesMs : (watched == 8 || watched == 12 ? kStreamsMs : (watched >= 10 && watched != 16 ? kEditMs : kAnalyzerMs)));
    const std::uint64_t now = now_ms();
    if (watched < 4 || watched == 30 || (watched == last.watched && generation == last.generation && (watched != 4 || ask_for == last.asked) &&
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
        // read only when the screen may launch it
        EwsView warning = s.ews_screen ? parse_ews(ask(s, kEwsPath, nullptr, 200)) : EwsView();
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_ews = std::move(warning);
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
            Session session;
            {
                const std::lock_guard<std::mutex> lock(g_lock);
                session = g_session;
            }
            const int profile = parse_rds_profile(ask(as_person(s, session), kPreferencesPath, nullptr, 200));
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation && profile >= 0 && !g_profile_order && !g_profile_kept) {
                g_rds_profile = profile;
            }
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
        ReceptionView reception = parse_reception(ask(s, "/api/reception", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_chain = std::move(chain);
            g_reception = std::move(reception);
        }
    } else if (watched == 13) {
        // every output is read with the state (below)
    } else if (watched == 15) {
        PreflightView check = parse_preflight(ask(s, "/api/v1/preflight", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_preflight = std::move(check);
        }
    } else if (watched == 16) {
        ProcessorView view = parse_processor(ask(s, kProcessorPath, nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            view.frame = std::move(g_processor.frame);  // the meters are read on their own
            g_processor = std::move(view);
        }
    } else if (watched == 17) {
        AudioView view = parse_audio(ask(s, "/api/audio", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            view.metered = std::move(g_audio.metered);  // the levels are read on their own
            view.levels = std::move(g_audio.levels);
            g_audio = std::move(view);
        }
    } else if (watched == 14) {
        ProgramsView programs = parse_programs(ask(s, "/api/mux-status", nullptr, 200));
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation == g_generation) {
            g_programs = std::move(programs);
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
        {
            CalibrationView calibration = parse_calibration(ask(s, kCalibrationPath, nullptr, 200));
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_calibration = std::move(calibration);
            }
        }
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
    int modes = -1;  // what is switched on, of the configuration below
    std::string modes_of_configuration;
    std::shared_ptr<const FactoryProfile> equipment;
    unsigned equipment_of = 0;  // the settings of the screen it was asked with
    std::uint64_t equipment_ms = 0;
    std::uint64_t last_poll = 0;
    int watched_last = 0;
    unsigned panel_of = 0;
    std::uint64_t panel_ms = 0;
    std::uint64_t levels_at = 0;
    std::uint64_t processor_at = 0;
    std::uint64_t clock_at = 0;
    std::uint64_t diagnosed_ms = 0;
    std::uint32_t usb_session = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(50));
        Settings s;
        Identity who;
        unsigned generation = 0;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            // a new session of the USB link, or its loss: everything is read again
            const std::uint32_t session = g_api.session();
            if (g_settings.source == Source::Usb && session != usb_session) {
                usb_session = session;
                forget_locked();
            }
            s = effective(g_settings);
            who = g_identity;
            generation = g_generation;
        }
        if (!can_ask(s)) {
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
        if (g_renew_asked.exchange(false)) {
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
        std::optional<bool> warning;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            warning.swap(g_ews_order);
        }
        if (warning) {
            WriteResult result;
            const std::string body = ews_command(new_command_id(), actor, server_time, *warning);
            if (!need_person && !body.empty()) {
                result = parse_write(ask(writer, kEwsPath, &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_ews_write = result.done ? 2 : 3;
                g_ews_why = result.why;
            }
            extra.at = 0;  // the state of the warning is read again at once
            continue;
        }
        std::optional<int> profile;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            profile.swap(g_profile_order);
        }
        if (profile && !actor.empty()) {
            const std::string body = rds_profile_command(new_command_id(), actor, server_time, *profile);
            // a preference: refused (a server without this profile) or not, the screen keeps the choice
            const bool taken = parse_refusal(ask(writer, kPreferencesPath, &body, 0)).done;
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation && !g_profile_order) g_profile_kept = !taken;
            continue;
        }
        std::optional<std::string> timing;  // of the clock
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            timing.swap(g_clock_order);
        }
        if (timing) {
            Refusal result;
            if (!need_person && !actor.empty()) {
                const std::string body = time_command(new_command_id(), actor, server_time, *timing);
                result = parse_refusal(ask(writer, kClockPath, &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_clock_write = result.done ? 2 : 3;
            }
            clock_at = 0;  // the clock is read again at once
            continue;
        }
        // the clock: now and then, the screen counts on by itself in between
        bool timeless = false;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            timeless = g_clock.valid && g_clock.utc_ms == 0;
        }
        if (clock_at == 0 || now_ms() - clock_at >= (timeless ? kClockRetryMs : kClockReadMs)) {
            clock_at = now_ms();
            const ClockView read = parse_clock(ask(s, kClockPath, nullptr, 200), now_ms());
            bool zones_wanted = false;
            {
                const std::lock_guard<std::mutex> lock(g_lock);
                if (generation == g_generation && read.valid) {
                    g_clock = read;
                    zones_wanted = g_zones == nullptr;
                }
            }
            if (zones_wanted) {
                auto zones = std::make_shared<const std::vector<std::string>>(parse_zones(ask(s, kClockZonesPath, nullptr, 200)));
                const std::lock_guard<std::mutex> lock(g_lock);
                if (generation == g_generation && !zones->empty()) {
                    g_zones = std::move(zones);
                }
            }
        }
        std::optional<std::pair<std::string, std::string>> processing;  // path and body
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            processing.swap(g_processor_order);
        }
        if (processing) {
            Refusal result;
            if (!need_person && !actor.empty()) {
                result = parse_refusal(ask(writer, processing->first.c_str(), &processing->second, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_processor_write = result.done ? 2 : 3;
                g_processor_code = result.code;
            }
            extra.at = 0;  // the processor is read again at once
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
            if (watched == 16 && asked - processor_at >= kProcessorMeterMs) {
                processor_at = asked;
                std::string unit;
                {
                    const std::lock_guard<std::mutex> lock(g_lock);
                    unit = g_processor_unit;
                }
                ProcessorFrame frame = parse_processor_frame(ask(s, processor_meters_path(unit).c_str(), nullptr, 200));
                const std::lock_guard<std::mutex> lock(g_lock);
                if (generation == g_generation) {
                    g_processor.frame = std::move(frame);
                }
            }
            if (watched == 17 && asked - processor_at >= kProcessorMeterMs) {
                processor_at = asked;
                std::string source;
                {
                    const std::lock_guard<std::mutex> lock(g_lock);
                    source = g_audio_source;
                }
                if (!source.empty()) {
                    const std::string body = ask(s, ("/api/audio/meters?source=" + source).c_str(), nullptr, 200);
                    const std::lock_guard<std::mutex> lock(g_lock);
                    if (generation == g_generation) {
                        apply_audio_meters(body, g_audio);
                    }
                }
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
        // each is asked only after the one before answered, so `ended` keeps how the first failure went
        LastAsk ended;
        const std::string system = ask(s, "/api/v1/system", nullptr, 200, kMaxAnswer, nullptr, &ended);
        const std::string telemetry =
            system.empty() ? std::string() : ask(s, "/api/v1/telemetry", nullptr, 200, kMaxAnswer, nullptr, &ended);
        const std::string alarms =
            telemetry.empty() ? std::string() : ask(s, "/api/v1/alarms", nullptr, 200, kMaxAnswer, nullptr, &ended);
        const bool silent = alarms.empty() && ended.reached != Reached::Status && ended.reached != Reached::Unreadable;
        int gateway = -1;
        const bool diagnose = silent && s.source == Source::Network && asked - diagnosed_ms >= kDiagnoseMs;
        if (diagnose) {
            diagnosed_ms = asked;
            gateway = ping_gateway();
        }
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
        if ((watched == 13 || watched == 30) && !alarms.empty()) {
            detail.outputs = parse_outputs(ask(s, "/api/v1/outputs", nullptr, 200));
        }
        // the path of the signal names RDS2 when its carriers are on
        if (watched == 30 && !alarms.empty()) {
            const edit::RdsDoc doc = edit::parse_rds(ask(s, "/api/v1/rds", nullptr, 200));
            const edit::Value* plan = doc.settings.find("rds2");
            detail.rds2_on = plan != nullptr && edit::flag(*plan, "on");
        }
        detail.server_version = version;
        if (!alarms.empty()) {
            const std::string key = std::to_string(generation) + "/" + configuration_of(system);
            if (watched == 13) {
                modes = modes_of(detail.outputs);
                modes_of_configuration = modes < 0 ? std::string() : key;
            } else if (key != modes_of_configuration) {
                modes = modes_of(parse_outputs(ask(s, "/api/v1/outputs", nullptr, 200)));
                modes_of_configuration = modes < 0 ? std::string() : key;
            }
        }
        if (!alarms.empty() && (equipment_of != generation || equipment_ms == 0 || asked - equipment_ms >= kEquipmentMs)) {
            if (equipment_of != generation) {
                equipment.reset();
            }
            // without an answer what was known stays; a server without the route never gives one
            if (auto told = parse_equipment(ask(s, "/api/v1/equipment", nullptr, 200))) {
                equipment = std::move(told);
            }
            equipment_of = generation;
            equipment_ms = asked;
        }
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation != g_generation) {
            continue;  // the settings changed while asking: the answer is of another server
        }
        g_identity = who;
        g_last_ask = ended;
        if (diagnose || !silent) {
            g_gateway_answers = gateway;
        }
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
        g_modes = modes;
        g_equipment = equipment;
        g_report_ms = asked;  // the age counts from before the question
        const NetMute told = parse_mute_request(system);
        if (told != NetMute::None || g_mute != NetMute::Failed) {
            g_mute = told;
        }
    }
}

// The level stream: open only while a page with meters is shown. Its own task, so that nothing waits for it.
std::mutex g_live_lock;  // guards g_live
live::Store g_live;
constexpr std::uint64_t kLiveRetryMs = 10000;  // after a server that does not give the stream (an older one, or switched off)

bool meters_shown(const Settings& s, int watched) {
    return can_ask(s) && s.live_meters && (watched == 1 || watched == 2 || watched == 8);
}

void keep_levels(std::string_view data) {
    if (auto meters = live::parse_frame(data)) {
        const std::lock_guard<std::mutex> lock(g_live_lock);
        g_live.meters = std::move(*meters);
        g_live.at_ms = now_ms();
    }
}

// The same over the USB link, where the computer reads the stream and passes each message on.
bool follow_levels(const Settings& s, unsigned generation) {
    const std::uint32_t id = g_api.subscribe("levels", s.token.empty() ? std::string() : "Bearer " + s.token, 10);
    bool heard = false;
    std::string data;
    while (id != 0) {
        vTaskDelay(pdMS_TO_TICKS(30));
        if (g_api.take_live(id, data)) {
            heard = true;
            keep_levels(data);
        }
        if (g_api.live_over(id)) {
            break;
        }
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation != g_generation || !meters_shown(effective(g_settings), g_watch)) {
            heard = true;
            break;
        }
    }
    g_api.unsubscribe();
    const std::lock_guard<std::mutex> lock(g_live_lock);
    g_live = live::Store();
    return heard;
}

// Reads the stream until it ends, the page changes or the settings do. False when the server does not give it.
bool read_levels(const Settings& s, unsigned generation) {
    if (s.source == Source::Usb) {
        return follow_levels(s, generation);
    }
    const std::string url = server_base(s) + "/api/levels/stream?rate=20&kinds=station,chain,fm_audio";
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = 2500;
    config.disable_auto_redirect = true;
    if (is_https(url)) {
        use_pin(config);
    }
    esp_http_client_handle_t client = nullptr;
    bool open = false;
    {
        // the certificate is looked at during the handshake only: the other requests need not wait for the stream
        std::optional<pin::Context::Scope> scope;
        if (is_https(url)) {
            scope.emplace(g_pin, s.cert_sha256, false);
        }
        client = esp_http_client_init(&config);
        if (client == nullptr) {
            return false;
        }
        const std::string bearer = "Bearer " + s.token;
        esp_http_client_set_header(client, "Authorization", bearer.c_str());
        open = esp_http_client_open(client, 0) == ESP_OK && esp_http_client_fetch_headers(client) >= 0 &&
               esp_http_client_get_status_code(client) == 200;
    }
    live::SseReader reader;
    char chunk[128];  // small, so that a frame is not held back until a large buffer fills
    while (open) {
        const int got = esp_http_client_read(client, chunk, sizeof chunk);
        if (got <= 0) {
            break;
        }
        reader.feed(std::string_view(chunk, static_cast<std::size_t>(got)), [](std::string_view event, std::string_view data) {
            if (event == "levels") {
                keep_levels(data);
            }
        });
        const std::lock_guard<std::mutex> lock(g_lock);
        if (generation != g_generation || !meters_shown(effective(g_settings), g_watch)) {
            break;
        }
    }
    esp_http_client_cleanup(client);
    const std::lock_guard<std::mutex> lock(g_live_lock);
    g_live = live::Store();
    return open;
}

void run_levels(void*) {
    std::uint64_t refused_ms = 0;
    unsigned refused_of = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(250));
        Settings s;
        unsigned generation = 0;
        bool may = false;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            s = effective(g_settings);
            generation = g_generation;
            may = !g_identity.actor.empty() && !g_identity.audit_only();
        }
        if (!may || !meters_shown(s, g_watch) || (refused_of == generation && refused_ms != 0 && now_ms() - refused_ms < kLiveRetryMs)) {
            continue;
        }
        refused_ms = read_levels(s, generation) ? 0 : now_ms();
        refused_of = generation;
    }
}

}  // namespace

usb::Channel& usb_channel() { return g_api; }

bool usable(const Settings& s) { return can_ask(s); }

std::optional<live::Meter> live_level(const std::string& id, std::uint64_t now) {
    const std::lock_guard<std::mutex> lock(g_live_lock);
    const live::Meter* meter = g_live.find(id, now);
    return meter == nullptr ? std::nullopt : std::optional<live::Meter>(*meter);
}

namespace {

// What was read belongs to another server, data source or session: it goes, and nobody stays signed in.
void forget_locked() {
    ++g_generation;
    g_identity = Identity();
    g_report.reset();
    g_last_ask = LastAsk();
    g_gateway_answers = -1;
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
    g_reception = ReceptionView();
    g_calibration = CalibrationView();
    g_programs = ProgramsView();
    g_rds_profile = 3;
    g_profile_kept = false;
    g_profile_order.reset();
    g_ews = EwsView();
    g_ews_order.reset();
    g_ews_write = 0;
    g_ews_why.clear();
    g_preflight = PreflightView();
    g_clock = ClockView();
    g_zones.reset();
    g_clock_order.reset();
    g_clock_write = 0;
    g_processor = ProcessorView();
    g_audio = AudioView();
    g_processor_order.reset();
    g_processor_write = 0;
    g_processor_code.clear();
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

}  // namespace

void configure(const Settings& settings) {
    const std::lock_guard<std::mutex> lock(g_lock);
    const bool other = settings.server_url != g_settings.server_url || settings.token != g_settings.token ||
                       settings.source != g_settings.source || settings.allow_plain_http != g_settings.allow_plain_http ||
                       settings.cert_sha256 != g_settings.cert_sha256;
    g_settings = settings;
    if (other) {
        forget_locked();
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

void ews(bool start) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_ews_write == 1 || !g_settings.ews_screen) {
        return;
    }
    g_ews_order = start;
    g_ews_write = 1;
    g_ews_why.clear();
}

void rds_profile(int profile) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (profile >= 0 && profile < kRdsProfileCount) {
        g_rds_profile = profile;
        g_profile_order = profile;
        g_profile_kept = true;  // until the server has answered
    }
}

void tune(const std::string& body) { analyzer_order("/api/analyzer/tuning", body); }

void processor_unit(const std::string& unit) {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_processor_unit = unit;
}

void clock(const std::string& parameters) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_clock_write == 1 || parameters.empty()) {
        return;
    }
    g_clock_order = parameters;
    g_clock_write = 1;
}

void processor(const std::string& path, const std::string& body) {
    const std::lock_guard<std::mutex> lock(g_lock);
    // only the routes of the audio processor that change it
    if (g_processor_write == 1 || body.empty() || (path != kProcessorPresetsPath && path.rfind("/api/processor/units/", 0) != 0)) {
        return;
    }
    g_processor_order = std::make_pair(path, body);
    g_processor_write = 1;
    g_processor_code.clear();
}

void analyzer(const std::string& path, const std::string& body) {
    // only these routes of the analyzer and of the reception: nothing else can be asked for this way
    for (const char* route : {rf::kAlarmsPath, rf::kOptionsPath, kCalibrationPath, kReceptionSwitchPath}) {
        if (path == route) {
            analyzer_order(route, body);
        }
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
    // over the network only HTTPS; the USB cable goes nowhere but to the computer of the equipment
    if (!can_ask(g_settings) || (g_settings.source == Source::Network && !is_https(g_settings.server_url))) {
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
    xTaskCreate(run, "server", 16384, nullptr, 5, nullptr);
    xTaskCreate(run_levels, "levels", 8192, nullptr, 4, nullptr);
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

void audio_source(const std::string& source) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (g_audio_source != source) {
        g_audio_source = source;
        g_audio.metered.clear();
        g_audio.levels.clear();
    }
}

std::string bearer() {
    const std::lock_guard<std::mutex> lock(g_lock);
    return g_session.token.empty() ? std::string() : "Bearer " + g_session.token;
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
    if (g_settings.source == Source::Usb) {
        const usb::Offer offer = g_api.now();
        out.why = usb_why(offer.linked, offer.pages(), g_last_ask, out.linked);
    } else {
        LinkFacts facts = facts_of_network();
        facts.gateway_answers = g_gateway_answers;
        facts.ask = g_last_ask;
        out.why = link_why(g_settings, facts, out.linked);
        out.why_detail = link_detail(out.why, g_settings, facts);
    }
    out.mute = g_mute;
    out.audio_offered = g_settings.source == Source::Usb && g_api.now().linked && g_api.now().audio;
    out.may_mute = can_ask(g_settings) && g_identity.may_mute;
    out.audit_only = can_ask(g_settings) && g_identity.audit_only();
    out.may_configure = can_ask(g_settings) && g_identity.may_configure;
    out.may_change = can_ask(g_settings) && g_identity.may_change;
    out.may_programme = can_ask(g_settings) && g_identity.may_programme;
    out.may_arm = can_ask(g_settings) && g_identity.may_arm;
    out.renew_note = g_renew_note;
    const bool set_up = can_ask(g_settings);
    out.pin_mode = set_up && g_panel.needs_person();
    out.air_on = set_up && g_panel.arm;
    out.idle_s = g_panel.idle_s;
    out.commissioned = set_up ? g_panel.commissioned : -1;
    out.modes = out.linked ? g_modes : -1;
    out.equipment = out.linked ? g_equipment : nullptr;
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
        out.reception = g_reception;
        out.rds_profile = g_rds_profile;
        out.calibration = g_calibration;
        out.programs = g_programs;
        out.ews = g_ews;
        out.ews_write = g_ews_write;
        out.ews_why = g_ews_why;
        out.preflight = g_preflight;
        out.clock = g_clock;
        out.zones = g_zones;
        out.clock_write = g_clock_write;
        out.audio = g_audio;
        out.processor = g_processor;
        out.processor_write = g_processor_write;
        out.processor_code = g_processor_code;
        out.chain_network = g_chain;
    }
    return out;
}

}  // namespace synwave::hmi::net
