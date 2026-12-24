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
constexpr std::size_t kMaxAnswer = 128 * 1024;  // one reading for each quantity and instance
constexpr std::uint32_t kPollMs = 1000;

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
RenewNote g_renew_note = RenewNote::None;
std::atomic<int> g_watch{0};
struct Write {
    std::string key;
    std::string literal;
    long long generation = -1;
    bool confirm = false;
};
std::optional<Write> g_write;  // waiting to be sent
int g_write_state = 0;
std::string g_write_why;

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
// goes only to the address that was set, and over HTTPS only to the certificate that was paired.
std::string ask(const Settings& s, const char* path, const std::string* body, int wanted) {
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
        while ((got = esp_http_client_read(client, chunk, sizeof chunk)) > 0 && answer.size() < kMaxAnswer) {
            answer.append(chunk, static_cast<std::size_t>(got));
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

void run(void*) {
    unsigned seen = 0;
    std::string server_time;
    // the version of the server: asked again only when it can have changed
    std::string version;
    std::string version_of;
    std::uint64_t last_poll = 0;
    int watched_last = 0;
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
            if (!who.actor.empty()) {
                const std::string body = holdover_command(new_command_id(), who.actor, server_time);
                note = renew_note(ask(s, "/api/v1/clock/holdover/renew", &body, 0));
            }
            const std::lock_guard<std::mutex> lock(g_lock);
            if (generation == g_generation) {
                g_renew_note = note;
            }
            last_poll = 0;
            continue;
        }
        std::optional<Write> order;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            order.swap(g_write);
        }
        if (order) {
            WriteResult result;
            if (!who.actor.empty()) {
                const std::string body = settings_command(new_command_id(), who.actor, server_time, order->generation,
                                                          order->key, order->literal, order->confirm);
                const char* path = order->key.empty() ? "/api/v1/settings/rollback" : "/api/v1/settings";
                result = parse_write(ask(s, path, &body, 0));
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
        if (generation == seen && watched == watched_last && asked - last_poll < kPollMs) {
            continue;
        }
        seen = generation;
        watched_last = watched;
        last_poll = asked;
        if (who.actor.empty()) {
            who = parse_identity(ask(s, "/api/v1/me", nullptr, 200));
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
        const std::string dab = watched == 2 && !alarms.empty() ? ask(s, "/api/v1/telemetry/dab", nullptr, 200) : std::string();
        Details detail = parse_details(system, telemetry, alarms, fm, dab);
        if (watched == 3 && !alarms.empty()) {
            detail.equipment = parse_settings(ask(s, "/api/v1/settings", nullptr, 200));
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
        g_write.reset();
        g_write_state = 0;
        g_write_why.clear();
    }
}

void start(const Settings& settings) {
    configure(settings);
    xTaskCreate(run, "server", 10240, nullptr, 5, nullptr);
}

void mute() { g_mute_asked = true; }

void stop() { g_stop_asked = true; }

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
    out.may_programme = server_usable(g_settings) && g_identity.may_programme;
    out.may_arm = server_usable(g_settings) && g_identity.may_arm;
    out.renew_note = g_renew_note;
    out.write = g_write_state;
    out.write_why = g_write_why;
    if (out.linked) {
        out.detail = g_detail;
    }
    return out;
}

}  // namespace synwave::hmi::net
