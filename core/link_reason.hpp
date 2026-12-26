// =============================================================================
// SYNWAVE - core/link_reason.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Why the screen has no data from the server, from what the screen itself can see: its settings, its network and how the
// last question ended. The first thing that would stop the data is the one named, so that a person knows what to look at.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "settings.hpp"

namespace synwave::hmi {

enum class LinkWhy : std::uint8_t {
    None = 0,      // data is arriving
    NoServer,      // no server address saved
    NoToken,       // no access token saved
    NotPaired,     // HTTPS and no certificate fingerprint confirmed
    PlainHttp,     // plain HTTP off, or an address outside the local network
    NoNetwork,     // no cable address and no Wi-Fi network chosen
    WifiNotFound,  // the chosen network is not seen
    WifiRefused,   // the network refuses the password
    WifiJoining,   // not joined yet
    NoAddress,     // joined, and no address given (DHCP)
    NoRoute,       // no gateway, and the server is outside the local network
    GatewaySilent,  // on the network, and the router does not answer: nothing passes
    NameUnknown,    // the name of the server is not found
    NoAnswer,       // the server does not take the connection
    Certificate,    // the certificate is not the confirmed one
    TlsFailed,      // the secure connection fails for another reason
    TokenRefused,   // 401
    Forbidden,      // 403: the token may not read
    TooMany,        // 429
    ServerError,    // 5xx
    BadAnswer,      // an answer that is not understood (another program or version at that address)
    Waiting,        // nothing has failed yet: the first answer has not arrived
    UsbNoLink,      // USB link: the compute module does not answer
    UsbNoPages      // USB link: the compute module does not pass the pages
};
constexpr int kLinkWhys = static_cast<int>(LinkWhy::UsbNoPages) + 1;

// How the last question to the server ended.
enum class Reached : std::uint8_t { Nothing = 0, NameFailed, ConnectFailed, CertMismatch, TlsFailed, Status, Unreadable };

struct LastAsk {
    Reached reached = Reached::Nothing;
    int status = 0;  // of the HTTP answer, with Reached::Status
};

// What the radio last said about the chosen network.
enum class Radio : std::uint8_t { Joining = 0, Joined, NotFound, Refused };

struct LinkFacts {
    std::string address;   // of the cable or, without one, of the Wi-Fi; empty: none
    std::string netmask;   // of that interface
    std::string gateway;   // empty or 0.0.0.0: none
    Radio radio = Radio::Joining;
    int gateway_answers = -1;  // -1 not tried, 0 no, 1 yes
    LastAsk ask;
};

// The four numbers of a dotted IPv4 address.
inline bool ipv4_of(std::string_view text, std::uint32_t& out) {
    std::uint32_t value = 0;
    std::uint32_t part = 0;
    int parts = 0;
    int digits = 0;
    for (const char c : text) {
        if (c >= '0' && c <= '9') {
            part = part * 10 + static_cast<std::uint32_t>(c - '0');
            if (++digits > 3 || part > 255) {
                return false;
            }
        } else if (c == '.' && digits > 0 && parts < 3) {
            value = (value << 8) | part;
            part = 0;
            digits = 0;
            ++parts;
        } else {
            return false;
        }
    }
    if (parts != 3 || digits == 0) {
        return false;
    }
    out = (value << 8) | part;
    return true;
}

// True when `host` is certainly outside the network of the interface: an IPv4 address that the netmask keeps apart. A
// name cannot be told.
inline bool outside_subnet(std::string_view host, std::string_view address, std::string_view netmask) {
    std::uint32_t h = 0;
    std::uint32_t a = 0;
    std::uint32_t m = 0;
    return ipv4_of(host, h) && ipv4_of(address, a) && ipv4_of(netmask, m) && (h & m) != (a & m);
}

// What the settings alone say: None when a server can be asked.
inline LinkWhy setup_missing(const Settings& s) {
    if (!valid_server_url(s.server_url)) {
        return LinkWhy::NoServer;
    }
    if (!valid_token(s.token)) {
        return LinkWhy::NoToken;
    }
    if (is_https(s.server_url)) {
        return pin::is_valid(s.cert_sha256) ? LinkWhy::None : LinkWhy::NotPaired;
    }
    return s.allow_plain_http && !plain_http_outside(s.server_url) ? LinkWhy::None : LinkWhy::PlainHttp;
}

// Why there is no data. `linked` says that it is arriving.
inline LinkWhy link_why(const Settings& s, const LinkFacts& f, bool linked) {
    if (linked) {
        return LinkWhy::None;
    }
    const LinkWhy missing = setup_missing(s);
    if (missing != LinkWhy::None) {
        return missing;
    }
    if (f.address.empty()) {
        if (s.wifi_ssid.empty()) {
            return LinkWhy::NoNetwork;
        }
        switch (f.radio) {
            case Radio::Joined: return LinkWhy::NoAddress;
            case Radio::NotFound: return LinkWhy::WifiNotFound;
            case Radio::Refused: return LinkWhy::WifiRefused;
            case Radio::Joining: return LinkWhy::WifiJoining;
        }
    }
    // an answer of the server proves the network: what it says comes before any doubt about the way there
    if (f.ask.reached == Reached::Status) {
        if (f.ask.status == 401) {
            return LinkWhy::TokenRefused;
        }
        if (f.ask.status == 403) {
            return LinkWhy::Forbidden;
        }
        if (f.ask.status == 429) {
            return LinkWhy::TooMany;
        }
        if (f.ask.status >= 500) {
            return LinkWhy::ServerError;
        }
        return f.ask.status == 200 ? LinkWhy::Waiting : LinkWhy::BadAnswer;
    }
    if (f.ask.reached == Reached::Unreadable) {
        return LinkWhy::BadAnswer;
    }
    if (f.ask.reached == Reached::CertMismatch) {
        return LinkWhy::Certificate;
    }
    if (f.ask.reached == Reached::TlsFailed) {
        return LinkWhy::TlsFailed;
    }
    if (f.ask.reached == Reached::Nothing) {
        return LinkWhy::Waiting;
    }
    const bool no_gateway = f.gateway.empty() || f.gateway == "0.0.0.0";
    if (no_gateway && outside_subnet(host_of(s.server_url), f.address, f.netmask)) {
        return LinkWhy::NoRoute;
    }
    // some routers ignore a ping, so it only counts when the server cannot be reached either
    if (!no_gateway && f.gateway_answers == 0) {
        return LinkWhy::GatewaySilent;
    }
    return f.ask.reached == Reached::NameFailed ? LinkWhy::NameUnknown : LinkWhy::NoAnswer;
}

// Why there is no data over the USB link: no address, network or token of the screen take part.
inline LinkWhy usb_why(bool cable, bool pages, const LastAsk& ask, bool linked) {
    if (linked) {
        return LinkWhy::None;
    }
    if (!cable) {
        return LinkWhy::UsbNoLink;
    }
    if (!pages) {
        return LinkWhy::UsbNoPages;
    }
    if (ask.reached == Reached::Status) {
        if (ask.status == 401) {
            return LinkWhy::TokenRefused;
        }
        if (ask.status == 403) {
            return LinkWhy::Forbidden;
        }
        if (ask.status == 429) {
            return LinkWhy::TooMany;
        }
        if (ask.status >= 500) {
            return LinkWhy::ServerError;
        }
        return ask.status == 200 ? LinkWhy::Waiting : LinkWhy::BadAnswer;
    }
    if (ask.reached == Reached::Nothing) {
        return LinkWhy::Waiting;
    }
    return ask.reached == Reached::Unreadable ? LinkWhy::BadAnswer : LinkWhy::NoAnswer;
}

// What is added after the words of a reason: the figures that help to look for it.
inline std::string link_detail(LinkWhy why, const Settings& s, const LinkFacts& f) {
    switch (why) {
        case LinkWhy::NoRoute:
        case LinkWhy::NoAnswer:
        case LinkWhy::NameUnknown:
        case LinkWhy::Certificate:
        case LinkWhy::TlsFailed: return s.server_url;
        case LinkWhy::GatewaySilent: return f.gateway;
        case LinkWhy::WifiNotFound:
        case LinkWhy::WifiRefused:
        case LinkWhy::WifiJoining:
        case LinkWhy::NoAddress: return s.wifi_ssid;
        case LinkWhy::ServerError:
        case LinkWhy::BadAnswer:
            return f.ask.reached == Reached::Status ? "HTTP " + std::to_string(f.ask.status) : std::string();
        default: return {};
    }
}

}  // namespace synwave::hmi
