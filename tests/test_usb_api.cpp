// =============================================================================
// SYNWAVE - tests/test_usb_api.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The pages over the USB link, with the computer played by the test: frames of a request, an answer in parts, errors,
// time limits, live data, the loss of the link and why a page has no data.
#include "link_reason.hpp"
#include "panel_link.hpp"

#include <cstdio>
#include <string>
#include <vector>

#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (false)

using namespace synwave::hmi;

namespace {

std::string from_computer(MessageType type, std::uint32_t id, const std::string& payload) {
    Frame frame;
    frame.type = type;
    frame.command_id = id;
    frame.payload = payload;
    return encode_frame(frame);
}

std::string part(int status, int number, bool more, const std::string& body) {
    return "{\"status\":" + std::to_string(status) + ",\"part\":" + std::to_string(number) + ",\"more\":" + (more ? "true" : "false") +
           ",\"body\":" + json::quote(body) + "}";
}

std::vector<Frame> frames_of(const std::string& bytes, MessageType type) {
    std::vector<Frame> out;
    for (const Frame& frame : FrameReader().feed(bytes)) {
        if (frame.type == type) {
            out.push_back(frame);
        }
    }
    return out;
}

int nothing_before_the_offer() {
    usb::Channel api;
    PanelLink link;
    link.set_api(&api);
    CHECK(api.request("GET", "/api/v1/me", "", "", 100, 0) == 0);
    // a computer that gives the API but puts no token of its own cannot serve a screen that has none
    link.receive(from_computer(MessageType::HelloAck, 0, "{\"protocol\":1,\"api\":1,\"live\":1}"), 10);
    CHECK(api.now().linked && api.now().api && !api.now().token && !api.now().pages());
    CHECK(api.request("GET", "/api/v1/me", "", "", 100, 10) == 0);
    return 0;
}

int a_question_and_its_parts() {
    usb::Channel api;
    PanelLink link;
    link.set_api(&api);
    link.receive(from_computer(MessageType::HelloAck, 0, "{\"protocol\":1,\"api\":1,\"token\":1,\"live\":1}"), 0);
    const std::uint32_t id = api.request("GET", "/api/v1/system", "", "", 1000, 0);
    CHECK(id != 0);
    const std::vector<Frame> sent = frames_of(link.tick(20), MessageType::ApiRequest);
    CHECK(sent.size() == 1 && sent[0].command_id == id);
    CHECK(sent[0].payload == "{\"method\":\"GET\",\"path\":\"/api/v1/system\",\"body\":\"\",\"more\":false}");
    usb::Reply reply;
    link.receive(from_computer(MessageType::ApiResponse, id, part(200, 0, true, "{\"a\":")), 30);
    CHECK(!api.take(id, 40, reply));
    link.receive(from_computer(MessageType::ApiResponse, id, part(200, 1, false, "1}")), 50);
    CHECK(api.take(id, 60, reply));
    CHECK(reply.status == 200 && reply.body == "{\"a\":1}" && !reply.too_long && reply.error.empty());
    return 0;
}

int a_long_order_with_a_session() {
    usb::Channel api;
    api.offer({true, true, true, false});
    std::string body;
    while (body.size() < 5000) {
        body += "\"\xC3\xB1\"";  // quotes to escape and two-byte characters
    }
    const std::uint32_t id = api.request("POST", "/api/v1/settings", "Bearer abc", body, 100, 0);
    CHECK(id != 0);
    const std::vector<usb::Outgoing> sent = api.drain();
    CHECK(sent.size() > 5);
    std::string joined;
    for (std::size_t i = 0; i < sent.size(); ++i) {
        CHECK(sent[i].type == MessageType::ApiRequest && sent[i].id == id && sent[i].payload.size() <= kMaxPayload);
        const auto doc = json::parse(sent[i].payload);
        CHECK(doc.has_value());
        CHECK((doc->find("path") != nullptr) == (i == 0));
        CHECK((doc->string_at("authorization") == "Bearer abc") == (i == 0));
        CHECK(doc->find("more")->boolean == (i + 1 < sent.size()));
        joined += std::string(doc->string_at("body"));
    }
    CHECK(joined == body);
    CHECK(api.request("POST", "/api/v1/settings", "", std::string(usb::kMaxBody + 1, 'a'), 100, 0) == 0);
    return 0;
}

int errors_limits_and_loss() {
    usb::Channel api;
    api.offer({true, true, true, false});
    usb::Reply reply;
    // the computer has no answer of the server
    std::uint32_t id = api.request("GET", "/api/a", "", "", 100, 0);
    api.response(id, "{\"status\":0,\"error\":\"server_unreachable\"}", 10);
    CHECK(api.take(id, 10, reply) && reply.status == 0 && reply.error == "server_unreachable");
    // longer than the caller takes
    id = api.request("GET", "/api/a", "", "", 4, 0);
    api.response(id, part(200, 0, false, "12345"), 10);
    CHECK(api.take(id, 10, reply) && reply.too_long && reply.body.empty());
    // a part left out
    id = api.request("GET", "/api/a", "", "", 100, 0);
    api.response(id, part(200, 1, false, "x"), 10);
    CHECK(api.take(id, 10, reply) && reply.status == 0 && reply.error == "bad_answer");
    // the time limit of a question counts from the last part, that of an order is longer
    id = api.request("GET", "/api/a", "", "", 100, 0);
    api.response(id, part(200, 0, true, "x"), 3000);
    CHECK(!api.take(id, 3000 + usb::kReadTimeoutMs, reply));
    CHECK(api.take(id, 3001 + usb::kReadTimeoutMs, reply) && reply.error == "timeout" && reply.body.empty());
    id = api.request("POST", "/api/a", "", "{}", 100, 0);
    CHECK(!api.take(id, usb::kOrderTimeoutMs, reply));
    CHECK(api.take(id, usb::kOrderTimeoutMs + 1, reply) && reply.error == "timeout");
    // only four at once
    for (std::size_t i = 0; i < usb::kMaxWaiting; ++i) {
        CHECK(api.request("GET", "/api/a", "", "", 100, 0) != 0);
    }
    CHECK(api.request("GET", "/api/a", "", "", 100, 0) == 0);
    // a silent computer: what was waiting fails and nothing queued is sent later
    PanelLink link;
    usb::Channel second;
    link.set_api(&second);
    link.receive(from_computer(MessageType::HelloAck, 0, "{\"protocol\":1,\"api\":1,\"token\":1}"), 0);
    const std::uint32_t before = second.session();
    id = second.request("POST", "/api/a", "", "{}", 100, 0);
    CHECK(id != 0);
    const std::string out = link.tick(kLinkLostMs + 1);
    CHECK(frames_of(out, MessageType::ApiRequest).empty());
    CHECK(second.take(id, kLinkLostMs + 1, reply) && reply.error == "link_lost");
    CHECK(second.session() != before && !second.now().linked);
    return 0;
}

int live_data() {
    usb::Channel api;
    api.offer({true, true, true, false});
    CHECK(api.subscribe("levels", "", 10) == 0);  // the computer gives none
    api.offer({true, true, true, true});
    const std::uint32_t id = api.subscribe("levels", "", 10);
    CHECK(id != 0 && !api.live_over(id));
    std::vector<usb::Outgoing> sent = api.drain();
    CHECK(sent.size() == 1 && sent[0].type == MessageType::Subscribe && sent[0].payload == "{\"topic\":\"levels\",\"rate\":10}");
    std::string data;
    api.live(id, "{\"part\":0,\"more\":true,\"data\":\"ab\"}");
    CHECK(!api.take_live(id, data));
    api.live(id, "{\"part\":1,\"more\":false,\"data\":\"cd\"}");
    CHECK(api.take_live(id, data) && data == "abcd" && !api.take_live(id, data));
    // a message with a part left out is dropped whole
    api.live(id, "{\"part\":1,\"more\":false,\"data\":\"zz\"}");
    CHECK(!api.take_live(id, data));
    api.live(id, "{\"ended\":\"closed\"}");
    CHECK(api.live_over(id));
    api.unsubscribe();
    sent = api.drain();
    CHECK(sent.size() == 1 && sent[0].payload == "{\"topic\":\"none\"}");
    return 0;
}

int why_there_is_no_data() {
    const LastAsk none;
    CHECK(usb_why(false, false, none, false) == LinkWhy::UsbNoLink);
    CHECK(usb_why(true, false, none, false) == LinkWhy::UsbNoPages);
    CHECK(usb_why(true, true, none, false) == LinkWhy::Waiting);
    CHECK(usb_why(true, true, {Reached::Status, 401}, false) == LinkWhy::TokenRefused);
    CHECK(usb_why(true, true, {Reached::ConnectFailed, 0}, false) == LinkWhy::NoAnswer);
    CHECK(usb_why(true, true, none, true) == LinkWhy::None);
    return 0;
}

}  // namespace

int main() {
    const int failed = nothing_before_the_offer() + a_question_and_its_parts() + a_long_order_with_a_session() +
                       errors_limits_and_loss() + live_data() + why_there_is_no_data();
    return failed == 0 ? 0 : 1;
}
