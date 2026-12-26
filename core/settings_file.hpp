// =============================================================================
// SYNWAVE - core/settings_file.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The settings of the screen as a file of the microSD card (/synwave-settings.json) and back.
//
//   {"format":"synwave-hmi-settings","version":1,"settings":{...},"check":"<SHA-256 of the settings>"[,"secrets":{...}]}
//
// Without a passphrase the file holds no password and no token. With one (and the switch of the screen that allows it)
// the Wi-Fi password and the token go in encrypted: PBKDF2-HMAC-SHA256 with a random salt, ChaCha20-Poly1305 with a
// random nonce, the header and the check of the settings authenticated with them. The passphrase is never kept or written.
// The technician code, the certificate paired with the server, the switch of the card and that of passwords are never in
// the file. A file is taken whole or not at all, and nothing is changed here: load() says what would change. No hardware:
// tested on a computer.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "card_crypto.hpp"
#include "card_file.hpp"
#include "json.hpp"
#include "screen_text.hpp"  // kLanguages
#include "settings.hpp"
#include "themes.hpp"

namespace synwave::hmi::card {

constexpr const char* kFormat = "synwave-hmi-settings";
constexpr int kVersion = 1;
constexpr const char* kFileName = "/synwave-settings.json";
constexpr std::size_t kMinPassphrase = 10;
constexpr std::size_t kMaxPassphrase = 128;
constexpr std::uint32_t kIterations = 100000;
constexpr std::uint32_t kLeastIterations = 10000;
constexpr std::uint32_t kMostIterations = 500000;
constexpr std::size_t kSaltBytes = 16;

inline bool passphrase_usable(std::string_view passphrase) {
    return passphrase.size() >= kMinPassphrase && passphrase.size() <= kMaxPassphrase;
}

// The settings that travel, in the order of the file.
enum class Key {
    Language, Theme, Brightness, WifiName, ServerUrl, PlainHttp, DataSource, UpdateGithub, UpdatePackage,
    EditEquipment, EditRds, EditLevel, EditTimetable, EditMultiplex, EditNetwork, EditAnalyzer,
    RfScreens, LiveMeters, Ews, MenuAll
};

struct Field {
    Key key;
    const char* name;
    bool Settings::* flag;
    int Settings::* number;
    std::string Settings::* words;
    int low;
    int high;  // of a number; the longest of a text
    // a switch that opens something (updates, plain HTTP, changes from the screen, warnings): a file may close it,
    // never open it
    bool guarded;
};

inline const std::vector<Field>& fields() {
    static const std::vector<Field> list = {
        {Key::Language, "language", nullptr, &Settings::language, nullptr, 0, static_cast<int>(kLanguages.size()) - 1, false},
        {Key::Theme, "theme", nullptr, &Settings::theme, nullptr, 0, static_cast<int>(kThemes.size()) - 1, false},
        {Key::Brightness, "brightness", nullptr, &Settings::brightness, nullptr, kMinBrightness, kMaxBrightness, false},
        {Key::WifiName, "wifi_ssid", nullptr, nullptr, &Settings::wifi_ssid, 0, static_cast<int>(kMaxSsid), false},
        {Key::ServerUrl, "server_url", nullptr, nullptr, &Settings::server_url, 0, static_cast<int>(kMaxServerUrl), false},
        {Key::PlainHttp, "allow_plain_http", &Settings::allow_plain_http, nullptr, nullptr, 0, 0, true},
        {Key::DataSource, "source", nullptr, nullptr, nullptr, 0, 1, false},
        {Key::UpdateGithub, "update_github", &Settings::update_github, nullptr, nullptr, 0, 0, true},
        {Key::UpdatePackage, "update_package", &Settings::update_package, nullptr, nullptr, 0, 0, true},
        {Key::EditEquipment, "edit_equipment", &Settings::edit_equipment, nullptr, nullptr, 0, 0, true},
        {Key::EditRds, "edit_rds", &Settings::edit_rds, nullptr, nullptr, 0, 0, true},
        {Key::EditLevel, "edit_level", &Settings::edit_level, nullptr, nullptr, 0, 0, true},
        {Key::EditTimetable, "edit_timetable", &Settings::edit_timetable, nullptr, nullptr, 0, 0, true},
        {Key::EditMultiplex, "edit_multiplex", &Settings::edit_multiplex, nullptr, nullptr, 0, 0, true},
        {Key::EditNetwork, "edit_network", &Settings::edit_network, nullptr, nullptr, 0, 0, true},
        {Key::EditAnalyzer, "edit_analyzer", &Settings::edit_analyzer, nullptr, nullptr, 0, 0, true},
        {Key::RfScreens, "analyzer_screens", &Settings::analyzer_screens, nullptr, nullptr, 0, 0, false},
        {Key::LiveMeters, "live_meters", &Settings::live_meters, nullptr, nullptr, 0, 0, false},
        {Key::Ews, "ews_screen", &Settings::ews_screen, nullptr, nullptr, 0, 0, true},
        {Key::MenuAll, "menu_all", &Settings::menu_all, nullptr, nullptr, 0, 0, false},
    };
    return list;
}

// A value as the screen compares and shows it: "1"/"0" for a switch, the number, or the text.
inline std::string value_of(const Field& f, const Settings& s) {
    if (f.flag != nullptr) {
        return s.*f.flag ? "1" : "0";
    }
    if (f.number != nullptr) {
        return std::to_string(s.*f.number);
    }
    if (f.words != nullptr) {
        return s.*f.words;
    }
    return s.source == Source::Network ? "1" : "0";
}

// The settings object of the file.
inline std::string settings_text(const Settings& s) {
    std::string out = "{";
    for (const Field& f : fields()) {
        if (out.size() > 1) {
            out += ',';
        }
        out += json::quote(f.name) + ":";
        if (f.flag != nullptr) {
            out += s.*f.flag ? "true" : "false";
        } else if (f.words != nullptr) {
            out += json::quote(s.*f.words);
        } else {
            out += value_of(f, s);
        }
    }
    return out + "}";
}

namespace detail {

inline std::string check_of(const Settings& s) { return cardcrypto::to_hex(cardcrypto::sha256(settings_text(s))); }

inline std::string header(std::uint32_t iterations, const std::string& salt_hex, const std::string& check) {
    return std::string(kFormat) + ":" + std::to_string(kVersion) + ":" + std::to_string(iterations) + ":" + salt_hex + ":" + check;
}

inline cardcrypto::Key key_of(std::string_view passphrase, const std::string& salt, std::uint32_t iterations) {
    const cardcrypto::Digest digest = cardcrypto::pbkdf2_block(passphrase, reinterpret_cast<const std::uint8_t*>(salt.data()), salt.size(), iterations);
    cardcrypto::Key key{};
    for (std::size_t i = 0; i < key.size(); ++i) {
        key[i] = digest[i];
    }
    return key;
}

// One value of the file into the settings; false when it is not of its kind or out of its limits.
inline bool take(const Field& f, const json::Value& v, Settings& s) {
    if (f.flag != nullptr) {
        if (v.kind != json::Value::Kind::Boolean) {
            return false;
        }
        s.*f.flag = v.boolean;
        return true;
    }
    if (f.words != nullptr) {
        if (v.kind != json::Value::Kind::String || v.text.size() > static_cast<std::size_t>(f.high)) {
            return false;
        }
        for (const char c : v.text) {
            if (static_cast<unsigned char>(c) < 0x20) {
                return false;
            }
        }
        s.*f.words = v.text;
        return true;
    }
    if (v.kind != json::Value::Kind::Number || !(v.number >= f.low && v.number <= f.high) || v.number != static_cast<double>(static_cast<int>(v.number))) {
        return false;
    }
    if (f.number != nullptr) {
        s.*f.number = static_cast<int>(v.number);
    } else {
        s.source = v.number == 1 ? Source::Network : Source::Usb;
    }
    return true;
}

}  // namespace detail

// The text of the file. Empty when a passphrase was given that cannot be used. `salt` and `nonce` must be new random
// bytes each time; they are only used with secrets.
inline std::string export_text(const Settings& s, std::string_view passphrase, const std::uint8_t (&salt)[kSaltBytes],
                               const std::uint8_t (&nonce)[cardcrypto::kNonceBytes], std::uint32_t iterations = kIterations) {
    const std::string check = detail::check_of(s);
    std::string out = std::string("{\"format\":\"") + kFormat + "\",\"version\":" + std::to_string(kVersion) + ",\"settings\":" + settings_text(s) +
                      ",\"check\":\"" + check + "\"";
    if (!passphrase.empty()) {
        if (!passphrase_usable(passphrase) || iterations < kLeastIterations || iterations > kMostIterations) {
            return {};
        }
        const std::string salt_bytes(reinterpret_cast<const char*>(salt), kSaltBytes);
        const std::string salt_hex = cardcrypto::to_hex(salt, kSaltBytes);
        const std::string plain = "{\"wifi_password\":" + json::quote(s.wifi_password) + ",\"token\":" + json::quote(s.token) + "}";
        const std::string sealed = cardcrypto::encrypt(detail::key_of(passphrase, salt_bytes, iterations), nonce, detail::header(iterations, salt_hex, check), plain);
        out += ",\"secrets\":{\"kdf\":\"pbkdf2-sha256\",\"cipher\":\"chacha20-poly1305\",\"iterations\":" + std::to_string(iterations) + ",\"salt\":\"" + salt_hex +
               "\",\"nonce\":\"" + cardcrypto::to_hex(nonce, cardcrypto::kNonceBytes) + "\",\"data\":\"" +
               cardcrypto::to_hex(reinterpret_cast<const std::uint8_t*>(sealed.data()), sealed.size()) + "\"}";
    }
    return out + "}";
}

enum class Why { None, Invalid, Family, Version, Damaged, NeedsPassphrase, WrongPassphrase, Unchanged };
enum class Secret { Same, Taken, Forgotten };

struct Change {
    Key key;
    std::string before;
    std::string after;
};

struct Loaded {
    Why why = Why::None;
    bool has_secrets = false;
    Settings next;  // the settings as they would be; the ones of now with a refused file
    std::vector<Change> changes;
    std::vector<Key> kept;  // switches the file would open: left as they are
    Secret wifi_password = Secret::Same;
    Secret token = Secret::Same;
    bool pair_again = false;  // another server: its certificate has to be confirmed again
};

// Reads a file against the settings of now.
inline Loaded load(const Settings& current, std::string_view text, std::string_view passphrase) {
    Loaded out;
    out.next = current;
    const auto refused = [&out, &current](Why why) {
        out.why = why;
        out.next = current;
        out.changes.clear();
        out.kept.clear();
        out.wifi_password = out.token = Secret::Same;
        out.pair_again = false;
        return out;
    };
    if (text.size() > kMaxFile) {
        return refused(Why::Invalid);
    }
    const std::optional<json::Value> doc = json::parse(text);
    if (!doc || doc->kind != json::Value::Kind::Object) {
        return refused(Why::Invalid);
    }
    const std::string_view format = doc->string_at("format");
    if (format.empty()) {
        return refused(Why::Invalid);
    }
    if (format != kFormat) {
        return refused(Why::Family);
    }
    const json::Value* version = doc->find("version");
    if (version == nullptr || version->kind != json::Value::Kind::Number) {
        return refused(Why::Invalid);
    }
    if (version->number != kVersion) {
        return refused(Why::Version);
    }
    const json::Value* values = doc->find("settings");
    const std::string check(doc->string_at("check"));
    if (values == nullptr || values->kind != json::Value::Kind::Object || values->members.size() != fields().size() || check.empty()) {
        return refused(Why::Invalid);
    }
    Settings file = current;
    for (const Field& f : fields()) {
        const json::Value* v = values->find(f.name);
        if (v == nullptr || !detail::take(f, *v, file)) {
            return refused(Why::Invalid);
        }
    }
    if (check != detail::check_of(file)) {
        return refused(Why::Damaged);
    }
    if (!file.server_url.empty() && (!valid_server_url(file.server_url) || plain_http_outside(file.server_url))) {
        return refused(Why::Invalid);
    }

    std::string wifi_password;
    std::string token;
    if (const json::Value* secrets = doc->find("secrets"); secrets != nullptr) {
        out.has_secrets = true;
        if (secrets->string_at("kdf") != "pbkdf2-sha256" || secrets->string_at("cipher") != "chacha20-poly1305") {
            return refused(Why::Invalid);
        }
        const json::Value* count = secrets->find("iterations");
        const std::string salt_hex(secrets->string_at("salt"));
        std::string salt;
        std::string nonce;
        std::string sealed;
        if (count == nullptr || count->kind != json::Value::Kind::Number || !(count->number >= kLeastIterations && count->number <= kMostIterations) ||
            !cardcrypto::from_hex(salt_hex, salt) || salt.size() != kSaltBytes || !cardcrypto::from_hex(secrets->string_at("nonce"), nonce) ||
            nonce.size() != cardcrypto::kNonceBytes || !cardcrypto::from_hex(secrets->string_at("data"), sealed)) {
            return refused(Why::Invalid);
        }
        if (passphrase.empty()) {
            return refused(Why::NeedsPassphrase);
        }
        const auto iterations = static_cast<std::uint32_t>(count->number);
        std::string plain;
        if (!passphrase_usable(passphrase) ||
            !cardcrypto::decrypt(detail::key_of(passphrase, salt, iterations), reinterpret_cast<const std::uint8_t*>(nonce.data()),
                                 detail::header(iterations, salt_hex, check), sealed, plain)) {
            return refused(Why::WrongPassphrase);
        }
        const std::optional<json::Value> inside = json::parse(plain);
        if (!inside || inside->kind != json::Value::Kind::Object) {
            return refused(Why::Invalid);
        }
        wifi_password = inside->string_at("wifi_password");
        token = inside->string_at("token");
        if (wifi_password.size() > kMaxWifiPassword || (!token.empty() && !valid_token(token))) {
            return refused(Why::Invalid);
        }
    }

    Settings& next = out.next;
    for (const Field& f : fields()) {
        if (f.guarded && file.*f.flag && !(current.*f.flag)) {
            out.kept.push_back(f.key);
        } else if (f.flag != nullptr) {
            next.*f.flag = file.*f.flag;
        } else if (f.number != nullptr) {
            next.*f.number = file.*f.number;
        } else if (f.words != nullptr) {
            next.*f.words = file.*f.words;
        } else {
            next.source = file.source;
        }
    }
    // a stored password or token never goes to another network or another server
    const bool other_network = next.wifi_ssid != current.wifi_ssid;
    const bool other_server = next.server_url != current.server_url;
    if (other_network || !wifi_password.empty()) {
        next.wifi_password = wifi_password;
    }
    if (other_server) {
        next.cert_sha256.clear();
        next.token = token;
        out.pair_again = is_https(next.server_url);
    } else if (!token.empty()) {
        next.token = token;
    }
    const auto told = [](const std::string& before, const std::string& after) {
        if (before == after) {
            return Secret::Same;
        }
        return after.empty() ? Secret::Forgotten : Secret::Taken;
    };
    out.wifi_password = told(current.wifi_password, next.wifi_password);
    out.token = told(current.token, next.token);
    for (const Field& f : fields()) {
        if (value_of(f, current) != value_of(f, next)) {
            out.changes.push_back({f.key, value_of(f, current), value_of(f, next)});
        }
    }
    if (out.changes.empty() && out.wifi_password == Secret::Same && out.token == Secret::Same) {
        out.why = Why::Unchanged;
    }
    return out;
}

// Whether two sets of settings are the same in all a file may move: what was shown is applied only over the settings it
// was compared with.
inline bool same_settings(const Settings& a, const Settings& b) {
    return settings_text(a) == settings_text(b) && a.wifi_password == b.wifi_password && a.token == b.token && a.cert_sha256 == b.cert_sha256;
}

}  // namespace synwave::hmi::card
