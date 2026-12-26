// =============================================================================
// SYNWAVE - tests/test_link_reason.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "link_reason.hpp"
#include "screen_text.hpp"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (false)

int main() {
    using namespace synwave::hmi;
    Settings s;
    LinkFacts f;
    // what is missing in the settings comes first, one step at a time
    CHECK(link_why(s, f, false) == LinkWhy::NoServer);
    s.server_url = "https://192.168.1.10:8443";
    CHECK(link_why(s, f, false) == LinkWhy::NoToken);
    s.token = "abc";
    CHECK(link_why(s, f, false) == LinkWhy::NotPaired);
    s.cert_sha256 = std::string(64, 'a');
    CHECK(setup_missing(s) == LinkWhy::None);
    Settings plain = s;
    plain.server_url = "http://192.168.1.10";
    CHECK(link_why(plain, f, false) == LinkWhy::PlainHttp);
    CHECK(link_why(s, f, true) == LinkWhy::None);

    // no address: the radio says why
    CHECK(link_why(s, f, false) == LinkWhy::NoNetwork);
    s.wifi_ssid = "Studio";
    CHECK(link_why(s, f, false) == LinkWhy::WifiJoining);
    f.radio = Radio::NotFound;
    CHECK(link_why(s, f, false) == LinkWhy::WifiNotFound);
    f.radio = Radio::Refused;
    CHECK(link_why(s, f, false) == LinkWhy::WifiRefused);
    f.radio = Radio::Joined;
    CHECK(link_why(s, f, false) == LinkWhy::NoAddress);
    CHECK(link_detail(LinkWhy::NoAddress, s, f) == "Studio");

    f.address = "192.168.5.20";
    f.netmask = "255.255.255.0";
    f.gateway = "0.0.0.0";
    CHECK(link_why(s, f, false) == LinkWhy::Waiting);
    f.ask = {Reached::ConnectFailed, 0};
    CHECK(link_why(s, f, false) == LinkWhy::NoRoute);  // 192.168.1.x from 192.168.5.x without a gateway
    f.gateway = "192.168.5.1";
    CHECK(link_why(s, f, false) == LinkWhy::NoAnswer);
    f.gateway_answers = 0;  // associated and nothing passes
    CHECK(link_why(s, f, false) == LinkWhy::GatewaySilent);
    CHECK(link_detail(LinkWhy::GatewaySilent, s, f) == "192.168.5.1");
    f.gateway_answers = 1;
    f.ask = {Reached::NameFailed, 0};
    CHECK(link_why(s, f, false) == LinkWhy::NameUnknown);
    f.ask = {Reached::CertMismatch, 0};
    CHECK(link_why(s, f, false) == LinkWhy::Certificate);
    f.ask = {Reached::TlsFailed, 0};
    CHECK(link_why(s, f, false) == LinkWhy::TlsFailed);
    f.ask = {Reached::Unreadable, 0};
    CHECK(link_why(s, f, false) == LinkWhy::BadAnswer);

    // an answer of the server is believed, whatever the ping said
    f.gateway_answers = 0;
    const struct {
        int status;
        LinkWhy why;
    } answers[] = {{401, LinkWhy::TokenRefused}, {403, LinkWhy::Forbidden}, {429, LinkWhy::TooMany},
                   {503, LinkWhy::ServerError},  {404, LinkWhy::BadAnswer}, {200, LinkWhy::Waiting}};
    for (const auto& answer : answers) {
        f.ask = {Reached::Status, answer.status};
        CHECK(link_why(s, f, false) == answer.why);
    }
    f.ask = {Reached::Status, 503};
    CHECK(link_detail(LinkWhy::ServerError, s, f) == "HTTP 503");

    // a name cannot be said to be outside the network; numbers that are not an address are refused
    CHECK(!outside_subnet("synwave.local", "192.168.5.20", "255.255.255.0"));
    CHECK(!outside_subnet("192.168.5.9", "192.168.5.20", "255.255.255.0"));
    std::uint32_t value = 0;
    CHECK(!ipv4_of("1.2.3", value) && !ipv4_of("1.2.3.256", value) && !ipv4_of("a.b.c.d", value));

    // every reason has its words, in the order of the enum
    const std::size_t first = static_cast<std::size_t>(Text::why_no_server);
    CHECK(static_cast<std::size_t>(Text::why_usb_no_pages) - first + 1 == static_cast<std::size_t>(kLinkWhys - 1));
    return 0;
}
