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

namespace synwave::hmi {

enum class Source : std::uint8_t { Usb = 0, Network = 1 };

constexpr int kMinBrightness = 10;
constexpr int kMaxBrightness = 100;
constexpr std::size_t kMaxSsid = 32;
constexpr std::size_t kMaxWifiPassword = 63;
constexpr std::size_t kMaxServerUrl = 127;
constexpr std::size_t kMaxToken = 127;

struct Settings {
    int language = 0;
    int theme = 0;
    int brightness = 80;
    std::string wifi_ssid;
    std::string wifi_password;
    std::string server_url;  // http(s)://host[:port], empty: none
    std::string token;       // of a user of the server; never shown again once saved
    bool allow_plain_http = false;
    Source source = Source::Usb;
    bool update_github = false;
    bool update_package = false;
};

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

// Whether the screen may talk to this server with these settings. The token never leaves over plain HTTP unless a
// person switched that on.
inline bool server_usable(const Settings& s) {
    return valid_server_url(s.server_url) && valid_token(s.token) &&
           (s.server_url.rfind("https://", 0) == 0 || s.allow_plain_http);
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
