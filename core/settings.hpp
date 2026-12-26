// =============================================================================
// SYNWAVE - core/settings.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What a person can set on the screen, with the defaults of a new one and the limits of each value. Everything that
// reaches outside the screen (the network server, plain HTTP, updates) starts switched off.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "server_pin.hpp"

namespace synwave::hmi {

enum class Source : std::uint8_t { Usb = 0, Network = 1 };

constexpr int kMinBrightness = 10;
constexpr int kMaxBrightness = 100;
constexpr std::size_t kMaxSsid = 32;
constexpr std::size_t kMaxWifiPassword = 63;
constexpr std::size_t kMaxServerUrl = 127;
constexpr std::size_t kMaxToken = 127;
constexpr int kSetupSteps = 6;  // of the setup assistant; the last one says it is finished

struct Settings {
    int language = 0;
    int theme = 0;
    int brightness = 80;
    std::string wifi_ssid;
    std::string wifi_password;
    std::string server_url;  // http(s)://host[:port], empty: none
    std::string token;       // of a user of the server; never shown again once saved
    bool allow_plain_http = false;  // only ever to an address of the local network
    std::string cert_sha256;        // fingerprint of the certificate of the server, set by pairing
    Source source = Source::Usb;
    bool update_github = false;
    bool update_package = false;
    int setup_step = 0;  // where the setup assistant was left
    bool setup_offered = false;  // it was opened by itself once, on equipment never set up
    // What may be changed from this screen, each switchable. On as shipped: every change still needs the permission of
    // the server, a person signed in or the technician code (none is set from the factory), and a confirmation.
    bool edit_equipment = true;  // the settings of the equipment and the alarm limits
    bool edit_rds = true;        // RDS and its data sources
    bool edit_level = true;      // the output level set by hand
    bool edit_timetable = true;  // the output level timetable
    bool edit_multiplex = true;  // the DAB multiplex of streaming stations
    bool edit_network = true;    // the network settings of the DAB chain
    bool edit_analyzer = true;   // the receiver, limits and parts of the RF analyzer
    // The RF analyzer screens (tabs of the FM and DAB pages). They only show what a receiver measures.
    bool analyzer_screens = true;
    bool live_meters = true;  // the meters follow the level stream of the server (GET /api/levels/stream)
    bool ews_screen = false;   // an emergency warning may be launched from this screen (core/ews.hpp)
    bool menu_all = false;     // every page is offered, whatever the transmitter is switched on for (core/menu.hpp)
    // The microSD card of the display (core/settings_file.hpp). Both off as shipped and never taken from a file.
    bool card_enabled = false;    // the settings may be saved to the card and loaded from it
    bool card_passwords = false;  // a copy made with a passphrase may carry the Wi-Fi password and the token, encrypted
};

enum class Editing : std::uint8_t { Equipment = 0, Rds, Level, Timetable, Multiplex, ChainNetwork, Analyzer };
constexpr int kEditings = 7;

inline bool editing(const Settings& s, Editing what) {
    switch (what) {
        case Editing::Equipment: return s.edit_equipment;
        case Editing::Rds: return s.edit_rds;
        case Editing::Level: return s.edit_level;
        case Editing::Timetable: return s.edit_timetable;
        case Editing::Multiplex: return s.edit_multiplex;
        case Editing::ChainNetwork: return s.edit_network;
        case Editing::Analyzer: return s.edit_analyzer;
    }
    return false;
}

// Which switch a setting of the catalog ("fm.1.rds_ps") falls under.
inline Editing editing_of(std::string_view key) {
    if (key.find(".rds_") != std::string_view::npos) {
        return Editing::Rds;
    }
    return key.find(".level_db") != std::string_view::npos ? Editing::Level : Editing::Equipment;
}

inline void set_editing(Settings& s, Editing what, bool on) {
    switch (what) {
        case Editing::Equipment: s.edit_equipment = on; break;
        case Editing::Rds: s.edit_rds = on; break;
        case Editing::Level: s.edit_level = on; break;
        case Editing::Timetable: s.edit_timetable = on; break;
        case Editing::Multiplex: s.edit_multiplex = on; break;
        case Editing::ChainNetwork: s.edit_network = on; break;
        case Editing::Analyzer: s.edit_analyzer = on; break;
    }
}

constexpr int clamp_brightness(int value) {
    return value < kMinBrightness ? kMinBrightness : (value > kMaxBrightness ? kMaxBrightness : value);
}

// A server address: http or https, a host name or IPv4 address, an optional port, nothing else.
inline bool valid_server_url(std::string_view url) {
    if (url.size() > kMaxServerUrl) {
        return false;
    }
    std::string_view rest;
    if (url.substr(0, 7) == "http://") {
        rest = url.substr(7);
    } else if (url.substr(0, 8) == "https://") {
        rest = url.substr(8);
    } else {
        return false;
    }
    if (!rest.empty() && rest.back() == '/') {
        rest.remove_suffix(1);
    }
    const std::size_t colon = rest.find(':');
    const std::string_view host = rest.substr(0, colon);
    if (host.empty()) {
        return false;
    }
    for (char c : host) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-';
        if (!ok) {
            return false;
        }
    }
    if (colon == std::string_view::npos) {
        return true;
    }
    const std::string_view port = rest.substr(colon + 1);
    if (port.empty() || port.size() > 5) {
        return false;
    }
    std::uint32_t number = 0;
    for (char c : port) {
        if (c < '0' || c > '9') {
            return false;
        }
        number = number * 10 + static_cast<std::uint32_t>(c - '0');
    }
    return number > 0 && number <= 65535;
}

// A token travels in a request header: visible ASCII only.
inline bool valid_token(std::string_view token) {
    if (token.empty() || token.size() > kMaxToken) {
        return false;
    }
    for (char c : token) {
        if (c <= ' ' || c > '~') {
            return false;
        }
    }
    return true;
}

inline bool is_https(std::string_view url) { return url.substr(0, 8) == "https://"; }

// The host of a valid server address.
inline std::string_view host_of(std::string_view url) {
    const std::size_t start = url.find("://");
    if (start == std::string_view::npos) {
        return {};
    }
    const std::string_view rest = url.substr(start + 3);
    return rest.substr(0, rest.find_first_of(":/"));
}

// An address of the local network: a private, loopback or link-local IPv4 address, "localhost" or a ".local" name.
inline bool local_host(std::string_view host) {
    if (host == "localhost" || (host.size() > 6 && host.substr(host.size() - 6) == ".local")) {
        return true;
    }
    int part[4] = {0, 0, 0, 0};
    int parts = 0;
    int digits = 0;
    for (char c : host) {
        if (c >= '0' && c <= '9') {
            part[parts] = part[parts] * 10 + (c - '0');
            if (++digits > 3 || part[parts] > 255) {
                return false;
            }
        } else if (c == '.' && digits > 0 && parts < 3) {
            ++parts;
            digits = 0;
        } else {
            return false;
        }
    }
    if (parts != 3 || digits == 0) {
        return false;
    }
    return part[0] == 10 || part[0] == 127 || (part[0] == 192 && part[1] == 168) ||
           (part[0] == 172 && part[1] >= 16 && part[1] <= 31) || (part[0] == 169 && part[1] == 254);
}

// What a person typed as the address: without a scheme it is HTTPS.
inline std::string complete_url(std::string_view typed) {
    std::string url(typed);
    if (!url.empty() && url.find("://") == std::string::npos) {
        url.insert(0, "https://");
    }
    return url;
}

// Plain HTTP stays inside the local network, whether or not it is switched on.
inline bool plain_http_outside(std::string_view url) {
    return url.substr(0, 7) == "http://" && !local_host(host_of(url));
}

// Whether the screen may talk to this server with these settings. Over HTTPS the certificate must have been paired;
// plain HTTP needs the switch a person turns on and an address of the local network.
inline bool server_usable(const Settings& s) {
    if (!valid_server_url(s.server_url) || !valid_token(s.token)) {
        return false;
    }
    if (is_https(s.server_url)) {
        return pin::is_valid(s.cert_sha256);
    }
    return s.allow_plain_http && !plain_http_outside(s.server_url);
}

// Saves the address and the token as typed (an empty token keeps the saved one). A token and a certificate belong to
// their server: another address gets neither.
inline void set_server(Settings& s, const std::string& url, const std::string& token) {
    if (url != s.server_url) {
        s.cert_sha256.clear();
        s.token = token;
    } else if (!token.empty()) {
        s.token = token;
    }
    s.server_url = url;
}

// Keeps the certificate a person confirmed. When it replaces another one, the token is forgotten: the new certificate
// does not get what was given to the old one.
inline void pair_server(Settings& s, const std::string& fingerprint) {
    if (!pin::is_valid(fingerprint)) {
        return;
    }
    if (!s.cert_sha256.empty() && s.cert_sha256 != fingerprint) {
        s.token.clear();
    }
    s.cert_sha256 = fingerprint;
}

// `url` without a final slash, ready to take a path.
inline std::string server_base(const Settings& s) {
    std::string base = s.server_url;
    if (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    return base;
}

}  // namespace synwave::hmi
