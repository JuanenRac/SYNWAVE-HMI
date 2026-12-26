// =============================================================================
// SYNWAVE - tests/test_phone.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The screen end of the paired phones: the frames of the cable and the bytes of a phone, without a port or a socket.
#include <cstdio>
#include <string>

#include "panel_link.hpp"
#include "phone_link.hpp"
#include "phone_text.hpp"

using namespace synwave::hmi;

static int failures = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static Frame from_computer(MessageType type, std::uint32_t connection, std::string payload) {
    Frame frame;
    frame.type = type;
    frame.command_id = connection;
    frame.payload = std::move(payload);
    return frame;
}

static std::string take(PhoneRelay& relay, MessageType type, std::uint32_t connection) {
    const auto next = relay.next();
    CHECK(next && next->type == type && next->connection == connection);
    relay.written();
    return next ? next->payload : std::string();
}

static void base64_round_trips() {
    for (std::size_t size : {0u, 1u, 2u, 3u, 4u, 255u, 2048u}) {
        std::string data;
        for (std::size_t i = 0; i < size; ++i) data.push_back(static_cast<char>(i * 7 + 1));
        const auto back = from_base64(base64_of(data));
        CHECK(back && *back == data);
    }
    CHECK(base64_of("ab") == "YWI=");
    CHECK(!from_base64("abc") && !from_base64("a=bc") && !from_base64("ab!=") && !from_base64("a==="));
}

static void nothing_without_a_computer_that_offers_it() {
    PhoneRelay relay;
    CHECK(relay.connected() == 0);
    relay.open_window();
    CHECK(!relay.next());
    relay.frame(from_computer(MessageType::HelloAck, 0, "{\"protocol\":1}"), 0);
    CHECK(!relay.offered() && !relay.next() && relay.connected() == 0);
}

static void a_window_and_its_link() {
    PhoneRelay relay;
    relay.frame(from_computer(MessageType::HelloAck, 0, "{\"protocol\":1,\"phone\":1}"), 0);
    CHECK(relay.offered());
    CHECK(take(relay, MessageType::PhoneAsk, 0) == "{\"ask\":\"state\"}");
    relay.open_window(60);
    CHECK(take(relay, MessageType::PhoneAsk, 0) == "{\"ask\":\"open\",\"seconds\":60}");
    relay.frame(from_computer(MessageType::PhoneState, 0,
                              "{\"on\":true,\"control\":true,\"window\":{\"id\":\"0a1b2c3d\",\"secret\":\"ycnKy8zNzs_Q0dLT1NXW1w\",\"left_s\":60},"
                              "\"phones\":[{\"id\":\"ab\",\"name\":\"Pixel\",\"connected\":true}],\"note\":\"\"}"),
                1000);
    PhoneView view = relay.view(1000, "192.168.1.60");
    CHECK(view.open && view.left_s == 60 && view.control && view.phones.size() == 1 && view.phones[0].connected);
    CHECK(view.url == "synwave://phone?v=1&h=192.168.1.60&p=7443&w=0a1b2c3d&s=ycnKy8zNzs_Q0dLT1NXW1w");
    CHECK(relay.view(1000, "").url.empty());
    CHECK(!relay.view(61000, "192.168.1.60").open);
    // nothing that is not of the alphabet gets into the link
    relay.frame(from_computer(MessageType::PhoneState, 0,
                              "{\"window\":{\"id\":\"0a1b2c3d\",\"secret\":\"ycnKy8zNzs&h=evil.example\",\"left_s\":60},\"phones\":[]}"),
                1000);
    CHECK(!relay.view(1000, "192.168.1.60").open);
    relay.revoke("ab");
    CHECK(take(relay, MessageType::PhoneAsk, 0) == "{\"ask\":\"revoke\",\"id\":\"ab\"}");
}

static void bytes_of_a_phone_both_ways() {
    PhoneRelay relay;
    relay.frame(from_computer(MessageType::HelloAck, 0, "{\"protocol\":1,\"phone\":1}"), 0);
    take(relay, MessageType::PhoneAsk, 0);
    const std::uint32_t number = relay.connected();
    CHECK(number != 0);
    CHECK(take(relay, MessageType::PhoneOpen, number) == "{}");
    std::string data(5000, '\x80');
    relay.from_phone(number, data);
    std::string got;
    while (relay.next()) {
        const std::string payload = take(relay, MessageType::PhoneData, number);
        CHECK(payload.size() < kMaxPayload);
        got += *from_base64(payload.substr(6, payload.size() - 8));
    }
    CHECK(got == data);
    relay.frame(from_computer(MessageType::PhoneData, number, "{\"d\":\"" + base64_of("answer") + "\"}"), 0);
    relay.frame(from_computer(MessageType::PhoneClose, number, "{}"), 0);
    CHECK(!relay.ended(number));  // what is for the phone goes first
    CHECK(relay.for_phone(number) == "answer");
    CHECK(relay.ended(number));
    relay.disconnected(number);
    CHECK(!relay.next());  // the computer asked: it is not told back

    const std::uint32_t second = relay.connected();
    take(relay, MessageType::PhoneOpen, second);
    relay.disconnected(second);
    take(relay, MessageType::PhoneClose, second);

    const std::uint32_t third = relay.connected();
    for (std::size_t i = 0; i <= kPhoneQueue; ++i) relay.from_phone(third, "x");
    CHECK(!relay.room());
    relay.lost();
    CHECK(relay.ended(third) && !relay.offered() && !relay.next());
}

// The messages go through the end of the link with the same count as the rest, and reach the relay.
static void through_the_link() {
    PanelLink link;
    PhoneRelay relay;
    link.on_other([&relay](const Frame& frame, std::uint64_t now) { relay.frame(frame, now); });
    Frame hello = from_computer(MessageType::HelloAck, 0, "{\"protocol\":1,\"phone\":1}");
    link.receive(encode_frame(hello), 0);
    CHECK(relay.offered());
    FrameReader reader;
    const auto frames = reader.feed(link.encoded(MessageType::PhoneData, 7, "{\"d\":\"eA==\"}"));
    CHECK(frames.size() == 1 && frames[0].type == MessageType::PhoneData && frames[0].command_id == 7);
    link.receive(encode_frame(from_computer(MessageType::PhoneState, 0, "{\"control\":true,\"phones\":[{\"id\":\"ab\",\"name\":\"A\"}]}")), 0);
    CHECK(relay.view(0, "").phones.size() == 1);
}

static void every_text_in_the_eight_languages() {
    for (const PhoneRow& row : kPhoneTexts) {
        for (const char* words : row.words) CHECK(words != nullptr && words[0] != '\0');
    }
}

int main() {
    base64_round_trips();
    nothing_without_a_computer_that_offers_it();
    a_window_and_its_link();
    bytes_of_a_phone_both_ways();
    through_the_link();
    every_text_in_the_eight_languages();
    std::printf("PHONE=%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
