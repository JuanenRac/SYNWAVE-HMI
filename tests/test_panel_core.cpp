// =============================================================================
// SYNWAVE - tests/test_panel_core.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Host tests of what the screen decides without hardware: settings, themes, texts, the server answers and what an
// update must pass.
#include <cstdio>
#include <cstring>
#include <string>

#include "screen_text.hpp"
#include "server_client.hpp"
#include "server_pin.hpp"
#include "settings.hpp"
#include "themes.hpp"
#include "update_trust.hpp"

using namespace synwave::hmi;

static int failures = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static void settings_defaults_are_off() {
    const Settings s;
    CHECK(!s.allow_plain_http);
    CHECK(s.cert_sha256.empty());  // nothing is trusted from the factory
    CHECK(!s.update_github);
    CHECK(!s.update_package);
    CHECK(s.source == Source::Usb);
    CHECK(!server_usable(s));
    CHECK(clamp_brightness(0) == kMinBrightness);
    CHECK(clamp_brightness(500) == kMaxBrightness);
}

static void server_address_and_token() {
    CHECK(valid_server_url("https://synwave.local"));
    CHECK(valid_server_url("http://192.168.0.10:8470/"));
    CHECK(!valid_server_url("ftp://host"));
    CHECK(!valid_server_url("https://"));
    CHECK(!valid_server_url("https://user@host"));
    CHECK(!valid_server_url("https://host:0"));
    CHECK(!valid_server_url("https://host:70000"));
    CHECK(!valid_server_url("https://host/path"));
    CHECK(valid_token("abc-DEF_123"));
    CHECK(!valid_token("a b"));
    CHECK(!valid_token("a\r\nX: y"));
    CHECK(!valid_token(""));
    Settings s;
    s.server_url = "http://host:8470";
    s.token = "abc";
    CHECK(!server_usable(s));  // the token does not leave over plain HTTP by default
    s.allow_plain_http = true;
    CHECK(!server_usable(s));  // a name outside the local network, switch or not
    s.server_url = "http://192.168.0.10:8470";
    CHECK(server_usable(s));
    s.allow_plain_http = false;
    CHECK(!server_usable(s));
    s.server_url = "https://host/";
    CHECK(!server_usable(s));  // HTTPS needs a paired certificate
    s.cert_sha256 = std::string(64, 'a');
    CHECK(server_usable(s));
    CHECK(server_base(s) == "https://host");
}

static void local_addresses() {
    for (const char* host : {"localhost", "synwave.local", "10.0.0.1", "127.0.0.1", "192.168.1.20", "172.16.0.1", "172.31.255.254", "169.254.3.4"}) {
        CHECK(local_host(host));
    }
    for (const char* host : {"", ".local", "host", "example.org", "8.8.8.8", "172.32.0.1", "172.15.0.1", "192.169.0.1",
                             "192.168.1", "192.168.1.256", "192.168.1.1.example.org", "10.0.0.1.", "10..0.1", "local"}) {
        CHECK(!local_host(host));
    }
    CHECK(host_of("http://192.168.0.10:8470/") == "192.168.0.10");
    CHECK(plain_http_outside("http://example.org"));
    CHECK(!plain_http_outside("http://10.1.2.3"));
    CHECK(!plain_http_outside("https://example.org"));
    CHECK(complete_url("192.168.0.10:8443") == "https://192.168.0.10:8443");
    CHECK(complete_url("http://10.0.0.2") == "http://10.0.0.2");
    CHECK(complete_url("").empty());
}

static void pairing() {
    const std::string first(64, '1');
    const std::string second(64, '2');
    Settings s;
    set_server(s, "https://synwave.local", "abc");
    pair_server(s, first);
    CHECK(s.cert_sha256 == first && s.token == "abc");  // the first pairing keeps the token typed with the address
    set_server(s, "https://synwave.local", "");
    CHECK(s.cert_sha256 == first && s.token == "abc");
    pair_server(s, first);
    CHECK(s.token == "abc");
    pair_server(s, "nonsense");
    CHECK(s.cert_sha256 == first);
    pair_server(s, second);
    CHECK(s.cert_sha256 == second && s.token.empty());  // another certificate does not get the old token
    set_server(s, "https://synwave.local", "def");
    set_server(s, "https://other.local", "");
    CHECK(s.cert_sha256.empty() && s.token.empty());  // nor another address the certificate or the token
}

static void certificate_pin() {
    std::uint8_t digest[pin::kDigestBytes];
    for (std::size_t i = 0; i < pin::kDigestBytes; ++i) {
        digest[i] = static_cast<std::uint8_t>(i * 9);
    }
    const std::string hex = pin::to_hex(digest, sizeof digest);
    CHECK(pin::is_valid(hex));
    CHECK(pin::matches(digest, hex));
    std::string other = hex;
    other[63] = other[63] == '0' ? '1' : '0';
    CHECK(!pin::matches(digest, other));
    CHECK(!pin::matches(digest, ""));
    CHECK(!pin::matches(nullptr, hex));
    CHECK(!pin::is_valid(std::string(64, 'G')));
    CHECK(pin::shown(hex).substr(0, 11) == "00:09:12:1B");
    CHECK(pin::shown(hex).find('\n') == 47);
    CHECK(pin::shown("abc").empty());
    pin::Context context;
    CHECK(!context.accept(digest));  // nothing wanted: nothing accepted
    {
        pin::Context::Scope scope(context, "", true);
        CHECK(context.accept(digest));  // pairing only reads it
        CHECK(scope.seen() == hex);
    }
    CHECK(!context.capture && !context.accept(digest));
    {
        pin::Context::Scope scope(context, other, false);
        CHECK(!context.accept(digest));
    }
    {
        pin::Context::Scope scope(context, hex, false);
        CHECK(context.accept(digest));
    }
}

static void texts_and_themes_are_complete() {
    for (const TextRow& row : kTexts) {
        for (const char* word : row.words) {
            CHECK(word != nullptr && std::strlen(word) > 0);
        }
    }
    CHECK(std::strcmp(text(Text::cancel, 1), "Cancelar") == 0);
    CHECK(std::strcmp(text(Text::cancel, 99), "Cancel") == 0);
    CHECK(std::strcmp(theme(0).name, "SYNWAVE") == 0);
    CHECK(theme(-1).accent == kThemes[0].accent);
    CHECK(theme(99).accent == kThemes[0].accent);
    CHECK(kThemes[0].accent == 0xD90429);
    for (const Palette& p : kThemes) {
        CHECK(p.text != p.background);
        CHECK(p.on_accent != p.accent);
    }
}

static void server_answers() {
    const Identity who = parse_identity(R"({"status":"ok","data":{"actor":"maria","role":"operator","permissions":["read","inhibit"]}})");
    CHECK(who.actor == "maria" && who.may_read && who.may_mute);
    CHECK(!parse_identity(R"({"status":"ok","data":{"actor":"v","permissions":["read"]}})").may_mute);
    CHECK(!parse_identity("nonsense").may_mute);
    CHECK(!who.audit_only());
    CHECK(parse_identity(R"({"status":"ok","data":{"actor":"eva","role":"auditor","permissions":["audit"]}})").audit_only());
    CHECK(!parse_identity(R"({"status":"ok","data":{"actor":"a","permissions":["read","audit"]}})").audit_only());
    // SIGNAL_READY is said in words in every language; a code not known is shown as it came.
    for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
        for (const Condition& condition : kConditions) {
            CHECK(condition_text(condition.code, language) != condition.code);
        }
    }
    CHECK(condition_text("SIGNAL_READY", 1) == "Señal lista en todos los canales activos");
    CHECK(condition_text("SOMETHING_NEW", 1) == "SOMETHING_NEW");
    const auto told = [](const char* status) {
        return parse_mute_request(std::string(R"({"status":"ok","data":{"transmitter":{"mute_request":{"status":")") + status + R"("}}}})");
    };
    CHECK(told("REQUESTED") == NetMute::Pending);
    CHECK(told("CONFIRMED") == NetMute::Confirmed);
    CHECK(told("UNCONFIRMED") == NetMute::Unconfirmed);
    CHECK(told("DONE") == NetMute::None);
    CHECK(parse_mute_request(R"({"status":"error"})") == NetMute::None);
    CHECK(answer_time(R"({"timestamp_utc":"2000-01-02T03:04:05Z"})") == "2000-01-02T03:04:05Z");
    const std::string command = mute_command("hmi-1", "maria", "2000-01-02T03:04:05Z");
    const auto doc = json::parse(command);
    CHECK(doc.has_value());
    CHECK(doc && doc->string_at("action") == "rf.inhibit" && doc->string_at("target") == "rf" && doc->members.size() == 5);
    const auto stop = json::parse(stop_command("hmi-2", "maria", ""));
    CHECK(stop && stop->string_at("action") == "transmitter.stop" && stop->string_at("target") == "transmitter" &&
          stop->members.size() == 5);
    const auto renew = json::parse(holdover_command("hmi-3", "maria", ""));
    CHECK(renew && renew->string_at("action") == "holdover.renew" && renew->string_at("target") == "clock" &&
          renew->find("parameters") != nullptr);
    CHECK(parse_identity("{\"status\":\"ok\",\"data\":{\"actor\":\"a\",\"permissions\":[\"arm\"]}}").may_arm);
}

static void pin_mode_and_the_orders_of_a_person() {
    const Identity who = parse_identity(
        R"({"status":"ok","data":{"actor":"maria","permissions":["read","arm","transmit","acknowledge","clear_fault"]}})");
    CHECK(who.may_arm && who.may_transmit && who.may_ack && who.may_clear);
    // the settings of the equipment from a PIN session, which is given no configure
    CHECK(!who.may_configure);
    CHECK(parse_identity(R"({"status":"ok","data":{"actor":"e","permissions":["read"],"equipment_settings":true}})").may_configure);
    CHECK(!parse_identity(R"({"status":"ok","data":{"actor":"e","permissions":["read"],"equipment_settings":false}})").may_configure);
    CHECK(!parse_identity(R"({"status":"ok","data":{"actor":"v","permissions":["read"]}})").may_transmit);

    // unknown is not the same as off: nothing is written with the technician code until the server says PINs are off
    CHECK(parse_panel_info("").needs_person());
    CHECK(parse_panel_info(R"({"status":"error","error":{"code":"BUSY"}})").needs_person());
    CHECK(!parse_panel_info(R"({"status":"error","error":{"code":"NOT_FOUND"}})").needs_person());
    const PanelInfo off = parse_panel_info(R"({"status":"ok","data":{"pin":false,"arm":false,"idle_s":300,"commissioned":true}})");
    CHECK(off.known && !off.needs_person() && off.commissioned == 1 && off.idle_s == 300);
    const PanelInfo on = parse_panel_info(R"({"status":"ok","data":{"pin":true,"arm":true,"idle_s":900,"commissioned":false}})");
    CHECK(on.needs_person() && on.arm && on.idle_s == 900 && on.commissioned == 0);
    // out of 1 to 30 minutes: the default of 5
    CHECK(parse_panel_info(R"({"status":"ok","data":{"pin":true,"idle_s":5}})").idle_s == kIdleSeconds);
    CHECK(parse_panel_info(R"({"status":"ok","data":{"pin":true,"idle_s":99999}})").idle_s == kIdleSeconds);
    CHECK(parse_panel_info(R"({"status":"ok","data":{"pin":true}})").commissioned == -1);

    const Order arm{OrderKind::Arm, "boot-1", "LOAD", 7};
    CHECK(order_path(arm) == "/api/v1/transmitter/arm-request");
    const auto sent = json::parse(order_body(arm, "hmi-1", "maria", ""));
    CHECK(sent && sent->string_at("action") == "transmitter.arm" && sent->string_at("target") == "transmitter");
    const json::Value* parameters = sent ? sent->find("parameters") : nullptr;
    CHECK(parameters != nullptr && parameters->string_at("boot_id") == "boot-1" && parameters->string_at("destination") == "LOAD");
    CHECK(order_path({OrderKind::Arm, "boot-1", "SKY", 7}).empty());
    CHECK(order_path({OrderKind::Arm, "", "LOAD", 7}).empty());
    CHECK(order_path({OrderKind::Arm, "boot-1", "LOAD", -1}).empty());
    const Order activate{OrderKind::Activate, "arm-1", "digest", -1};
    CHECK(order_path(activate) == "/api/v1/transmitter/activate-request");
    CHECK(order_body(activate, "hmi-2", "maria", "").find("\"summary_digest\":\"digest\"") != std::string::npos);
    CHECK(order_path({OrderKind::Activate, "arm-1", "", -1}).empty());
    CHECK(order_path({OrderKind::Acknowledge, "a-1", "", -1}) == "/api/v1/alarms/a-1/acknowledge");
    CHECK(order_path({OrderKind::Acknowledge, "../x", "", -1}).empty());
    const auto ack = json::parse(order_body({OrderKind::Acknowledge, "a-1", "", -1}, "hmi-3", "maria", ""));
    CHECK(ack && ack->string_at("target") == "a-1" && ack->string_at("action") == "alarm.acknowledge" && ack->members.size() == 5);
    const Order clear{OrderKind::ClearFault, "a-1", "", -1};
    CHECK(order_path(clear) == "/api/v1/maintenance/clear-fault");
    const auto cleared = json::parse(order_body(clear, "hmi-4", "maria", ""));
    CHECK(cleared && cleared->string_at("action") == "fault.clear" && cleared->find("parameters") != nullptr);

    CHECK(password_login_body("m", "p").find("code") == std::string::npos);
    CHECK(password_login_body("m", "p", "123456").find("\"code\":\"123456\"") != std::string::npos);
}

// A signature made by another implementation (Node.js) with a throwaway key whose private half was not kept.
static void update_signature() {
    const std::array<std::uint8_t, 32> key{0xdd, 0xf9, 0x13, 0x29, 0x4d, 0x13, 0x2c, 0x23, 0x90, 0x5f, 0xd3, 0x77, 0xa8, 0xb0, 0x23, 0x17, 0x68, 0x70, 0xc5, 0x0e, 0xdc, 0x20, 0xac, 0x32, 0x1b, 0x21, 0x9f, 0x22, 0x32, 0x8b, 0x30, 0xca};
    const std::string hash = "02d6f1f144d1f5d65b002ef9345b956f9bcbee7e7022246c5d6aec3236fd14a1";
    const std::string signature = "f233cacfb3d9f20ce5f97fe4c744b3acf83881bba559ce380878a499e71abaae73c1ac062031d207aedb370b2b661dea1b41651ef184ea902382059ae58ee104";
    CHECK(signed_message("1.2.3", hash) == "synwave-pkg/1|hmi|1.2.3|" + hash);
    CHECK(signature_good("1.2.3", hash, signature, key));
    CHECK(!signature_good("1.2.4", hash, signature, key));
    CHECK(!signature_good("1.2.3", hash, signature));  // the real key did not sign this
    CHECK(!signature_good("1.2.3", hash, signature.substr(2), key));
    CHECK(refusal("synwave_hmi", "1.2.3", "1.2.3", "1.2.2", hash, signature, key).empty());
    CHECK(refusal("armor_solar_hmi", "1.2.3", "1.2.3", "1.2.2", hash, signature, key) == "wrong_content");
    CHECK(refusal("synwave_hmi", "1.2.2", "1.2.3", "1.2.2", hash, signature, key) == "wrong_version");
    CHECK(refusal("synwave_hmi", "1.2.3", "1.2.3", "1.2.3", hash, signature, key) == "not_newer");
    CHECK(refusal("synwave_hmi", "1.2.3", "1.2.3", "1.2.2", hash, signature) == "bad_signature");
}

static void releases_and_names() {
    CHECK(newer("0.0.10", "0.0.9"));
    CHECK(!newer("0.0.9", "0.0.9"));
    CHECK(!newer("x", "0.0.1"));
    CHECK(!parse_version("1.2"));
    CHECK(!parse_version("1..2.3"));
    CHECK(version_of_name("synwave-hmi-1.2.3-esp32p4-app.bin") == std::string("1.2.3"));
    CHECK(!version_of_name("synwave-hmi-1.2.3-esp32p4-complete.bin"));
    CHECK(!version_of_name("../synwave-hmi-1.2.3-esp32p4-app.bin"));
    const std::string base = "https://github.com/JuanenRac/SYNWAVE-HMI/releases/download/v1.2.3/synwave-hmi-1.2.3-esp32p4-app.bin";
    const auto asset = [](const std::string& url) {
        return "{\"name\":\"" + url.substr(url.rfind('/') + 1) + "\",\"browser_download_url\":\"" + url + "\"}";
    };
    std::string why;
    const std::string whole = "{\"tag_name\":\"v1.2.3\",\"assets\":[" + asset(base) + "," + asset(base + ".sha256") + "," +
                              asset(base + ".sig") + "]}";
    const auto release = parse_release(whole, why);
    CHECK(release && release->version == "1.2.3" && release->image_url == base);
    CHECK(!parse_release("{\"tag_name\":\"v1.2.3\",\"assets\":[" + asset(base) + "]}", why) && why == "incomplete_release");
    std::string elsewhere = whole;
    for (std::size_t at = elsewhere.find("JuanenRac/"); at != std::string::npos; at = elsewhere.find("JuanenRac/")) {
        elsewhere.replace(at, 10, "somebody/");
    }
    CHECK(!parse_release(elsewhere, why));
    CHECK(!parse_release("{}", why) && why == "no_release");
    CHECK(redirect_allowed("https://release-assets.githubusercontent.com/x?y"));
    CHECK(!redirect_allowed("http://github.com/x"));
    CHECK(!redirect_allowed("https://github.com.example.org/x"));
    CHECK(first_word("  abc  file\n") == "abc");
}

int main() {
    settings_defaults_are_off();
    server_address_and_token();
    local_addresses();
    pairing();
    certificate_pin();
    texts_and_themes_are_complete();
    server_answers();
    pin_mode_and_the_orders_of_a_person();
    update_signature();
    releases_and_names();
    if (failures != 0) {
        return 1;
    }
    std::puts("panel core ok");
    return 0;
}
