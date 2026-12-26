// =============================================================================
// SYNWAVE - tests/test_link.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Both ends of the USB link on a simulated port: frames, noise, the 3 s rule, the mute and the server mapping.
// Run with no argument for everything, or with the name of one case.
#include "led_driver.hpp"
#include "link_config.hpp"
#include "link_service.hpp"
#include "panel_app.hpp"
#include "panel_link.hpp"
#include "server_state.hpp"
#include "supervisor_link.hpp"
#include "supervisor_sim.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (false)

using namespace synwave::hmi;

namespace {

struct FakeSource final : StateSource {
    StateReport report;
    StateReport latest(std::uint64_t) override { return report; }
};

struct FakeSupervisor final : Supervisor {
    int calls = 0;
    MuteOutcome mute() override {
        ++calls;
        return {"accepted", ""};
    }
};

StateReport report(const char* state, const char* rf, const char* alarm = "NONE", std::uint32_t age = 0, bool mute = false) {
    StateReport r;
    r.state = state;
    r.rf = rf;
    r.alarm = alarm;
    r.age_ms = age;
    r.mute_requested = mute;
    return r;
}

// Moves the bytes both ways for `ms` milliseconds; `cable` false loses everything.
void run(PanelLink& panel, LinkService& service, std::uint64_t& now, std::uint64_t ms, bool cable = true) {
    for (const std::uint64_t end = now + ms; now < end; now += 50) {
        const std::string up = panel.tick(now);
        const std::string down = service.tick(now);
        if (cable) {
            panel.receive(down, now);
            panel.receive(service.receive(up, now), now);
        }
    }
}

std::string frame_bytes(MessageType type, std::uint32_t id, const std::string& payload, std::uint8_t version = kProtocolVersion) {
    Frame f;
    f.version = version;
    f.type = type;
    f.command_id = id;
    f.payload = payload;
    return encode_frame(f);
}

std::vector<Frame> read(const std::string& bytes) { return FrameReader().feed(bytes); }

int frame_format() {
    CHECK(crc32c("123456789") == 0xE3069283u);
    // Payload lengths around the COBS block size, with and without zero bytes, and the largest one.
    for (const std::size_t n : {0u, 1u, 245u, 246u, 247u, 253u, 254u, 255u, 500u, 4096u}) {
        for (const char fill : {'a', '\0'}) {
            const std::string data(n, fill);
            const std::string encoded = cobs_encode(data);
            CHECK(encoded.find('\0') == std::string::npos);
            CHECK(cobs_decode(encoded) == data);
            const std::string wire = frame_bytes(MessageType::State, 7, data);
            CHECK(!wire.empty() && wire.back() == '\0' && wire.find('\0') == wire.size() - 1);
            CHECK(wire.size() <= kMaxEncoded + 1);
            const std::vector<Frame> got = read(wire);
            CHECK(got.size() == 1 && got[0].payload == data && got[0].command_id == 7 && got[0].type == MessageType::State);
        }
    }
    CHECK(encode_frame(Frame{1, MessageType::State, 0, 0, std::string(kMaxPayload + 1, 'a')}).empty());
    return 0;
}

int noise_and_cuts() {
    FrameReader reader;
    const std::string good = frame_bytes(MessageType::Ping, 0, "{}");
    // Boot text, a cut frame, a damaged frame and an endless line: each is dropped and the next frame is read.
    CHECK(reader.feed("ESP-ROM: boot message\r\n").empty());
    CHECK(reader.feed(std::string(1, '\0')).empty());
    CHECK(reader.feed(good.substr(0, good.size() / 2)).empty());
    CHECK(reader.feed(std::string(1, '\0') + good).size() == 1);
    std::string damaged = good;
    damaged[3] = static_cast<char>(damaged[3] ^ 0x10);
    CHECK(reader.feed(damaged).empty());
    CHECK(reader.feed(std::string(3 * kMaxEncoded, 'x') + '\0').empty());
    CHECK(reader.feed(good).size() == 1);
    CHECK(reader.dropped() >= 4);
    // A frame given byte by byte.
    std::size_t got = 0;
    for (const char c : good) {
        got += reader.feed(std::string_view(&c, 1)).size();
    }
    CHECK(got == 1);
    // Random bytes with a fixed seed never produce a frame and never stop the reader.
    std::uint32_t seed = 12345;
    std::string junk;
    for (int i = 0; i < 100000; ++i) {
        seed = seed * 1103515245u + 12345u;
        junk.push_back(static_cast<char>(seed >> 16));
    }
    CHECK(reader.feed(junk).empty());
    CHECK(reader.feed(std::string(1, '\0') + good).size() == 1);
    return 0;
}

int json_reader() {
    CHECK(json::parse("{\"a\":[1,-2.5e2,true,null,\"\\u00e9\\n\"]}"));
    for (const char* bad : {"", "{", "{}x", "{\"a\":1,\"a\":2}", "{\"a\":01}", "{'a':1}", "[1,]", "\"\x01\"", "nul", "{\"a\" 1}"}) {
        CHECK(!json::parse(bad));
    }
    CHECK(!json::parse(std::string(100000, '[')));
    CHECK(json::parse(json::quote("a\"b\\c\n\x02"))->text == "a\"b\\c\n\x02");
    return 0;
}

int view_of_each_state() {
    const auto view = [](const StateReport& r) { return panel_state(r, 0); };
    CHECK(view(report("TX_ACTIVE", "ACTIVE")) == EquipmentState::Transmitting);
    CHECK(view(report("ARMED_MUTED", "MUTED")) == EquipmentState::RfMuted);
    CHECK(view(report("TX_ACTIVE", "ACTIVE", "NONE", 0, true)) == EquipmentState::RfMuted);
    CHECK(view(report("TX_ACTIVE", "MUTED")) == EquipmentState::RfMuted);
    CHECK(view(report("DISARMED_READY", "MUTED")) == EquipmentState::Standby);
    CHECK(view(report("DISARMED_READY", "MUTED", "WARNING")) == EquipmentState::Standby);
    CHECK(view(report("FAULT_LATCHED", "FAULT-MUTED")) == EquipmentState::Alarm);
    CHECK(view(report("TX_ACTIVE", "ACTIVE", "ERROR")) == EquipmentState::Alarm);
    CHECK(view(report("ARMED_MUTED", "MUTED", "CRITICAL")) == EquipmentState::Alarm);
    // Unknown wins: no report, unlisted or unknown states, unread RF and contradictions.
    CHECK(panel_state(std::nullopt, 0) == EquipmentState::Unknown);
    for (const char* state : {"UNKNOWN", "BOOT_SAFE", "DISCOVERY", "SELF_TEST", "CONFIG_STAGING", "ARM_PENDING", "RECOVERY_CHECK", "SOMETHING"}) {
        CHECK(view(report(state, "MUTED", "CRITICAL")) == EquipmentState::Unknown);
    }
    CHECK(view(report("TX_ACTIVE", "UNKNOWN")) == EquipmentState::Unknown);
    CHECK(view(report("DISARMED_READY", "ACTIVE")) == EquipmentState::Unknown);
    CHECK(view(report("ARMED_MUTED", "ACTIVE")) == EquipmentState::Unknown);
    CHECK(view(report("DISARMED_READY", "MUTED", "UNKNOWN")) == EquipmentState::Unknown);
    return 0;
}

int data_older_than_3_s() {
    const StateReport tx = report("TX_ACTIVE", "ACTIVE");
    CHECK(panel_state(tx, 3000) == EquipmentState::Transmitting);
    CHECK(panel_state(tx, 3001) == EquipmentState::Unknown);
    // The age the compute module reports and the time on the display add up.
    CHECK(panel_state(report("TX_ACTIVE", "ACTIVE", "NONE", 2000), 1000) == EquipmentState::Transmitting);
    CHECK(panel_state(report("TX_ACTIVE", "ACTIVE", "NONE", 2000), 1001) == EquipmentState::Unknown);
    CHECK(panel_state(report("DISARMED_READY", "MUTED", "NONE", 0xFFFFFFFFu), 0xFFFFFFFFFFull) == EquipmentState::Unknown);
    // An alarm seen 3 s ago is not repeated as current either.
    CHECK(panel_state(report("FAULT_LATCHED", "FAULT-MUTED"), 3001) == EquipmentState::Unknown);
    CHECK(!parse_state_report("{\"state\":\"TX_ACTIVE\",\"rf\":\"ACTIVE\",\"alarm\":\"NONE\"}"));
    CHECK(!parse_state_report("{\"state\":\"TX_ACTIVE\",\"rf\":\"ACTIVE\",\"alarm\":\"NONE\",\"age_ms\":-1}"));
    CHECK(parse_state_report(to_json(report("TX_ACTIVE", "ACTIVE", "NONE", 5, true)))->mute_requested);
    // whether the equipment was ever set up travels too, and is not invented when nobody said it
    StateReport fresh = report("DISARMED_READY", "MUTED");
    CHECK(parse_state_report(to_json(fresh))->commissioned == -1);
    CHECK(to_json(fresh).find("commissioned") == std::string::npos);
    fresh.commissioned = 0;
    CHECK(parse_state_report(to_json(fresh))->commissioned == 0);
    fresh.commissioned = 1;
    CHECK(parse_state_report(to_json(fresh))->commissioned == 1);
    return 0;
}

int session_on_a_simulated_port() {
    FakeSource source;
    source.report = report("TX_ACTIVE", "ACTIVE");
    FakeSupervisor supervisor;
    LinkService service(source, supervisor);
    PanelLink panel;
    std::uint64_t now = 0;
    CHECK(panel.led_state(now) == EquipmentState::Unknown);
    CHECK(!panel.mute(now));
    run(panel, service, now, 2000);
    CHECK(panel.linked(now) && service.linked(now));
    CHECK(panel.led_state(now) == EquipmentState::Transmitting);
    CHECK(panel.peer_version() == kProtocolVersion);

    // The LEDs follow the state: white while transmitting, the chase once the link is gone.
    LedSimulator strip;
    LedConfig config;
    config.brightness = 255;
    config.max_current_ma = 1000;
    config.led_count = 8;
    LedController leds(strip, config);
    leds.update(panel.led_state(now), static_cast<std::uint32_t>(now));
    CHECK(strip.last().front() == kWhite && strip.last().back() == kWhite);

    run(panel, service, now, 1900, false);
    CHECK(panel.led_state(now) == EquipmentState::Transmitting);  // still inside the 3 s
    run(panel, service, now, 1000, false);
    CHECK(panel.led_state(now) == EquipmentState::Unknown);
    CHECK(!panel.linked(now) && !service.linked(now) && service.silent(now));
    leds.update(panel.led_state(now), static_cast<std::uint32_t>(now));
    int lit = 0;
    for (const Rgb& p : strip.last()) {
        lit += p != kBlack ? 1 : 0;
    }
    CHECK(lit == 2);  // the running dot and its tail, not a whole healthy strip

    // Back: a greeting, the whole state again, nothing old.
    source.report = report("DISARMED_READY", "MUTED");
    run(panel, service, now, 2000);
    CHECK(panel.led_state(now) == EquipmentState::Standby);

    // The link is fine but the data behind it is old.
    source.report = report("DISARMED_READY", "MUTED", "NONE", 3500);
    run(panel, service, now, 1500);
    CHECK(panel.linked(now) && panel.led_state(now) == EquipmentState::Unknown);

    // A state that cannot be read does not leave the previous one on the panel.
    source.report = report("DISARMED_READY", "MUTED");
    run(panel, service, now, 1500);
    panel.receive(frame_bytes(MessageType::State, 0, "{\"state\":"), now);
    CHECK(panel.led_state(now) == EquipmentState::Unknown);
    return 0;
}

int mute_orders() {
    FakeSource source;
    source.report = report("TX_ACTIVE", "ACTIVE");
    FakeSupervisor supervisor;
    LinkService service(source, supervisor);
    PanelLink panel;
    std::uint64_t now = 0;
    run(panel, service, now, 2000);
    CHECK(panel.mute(now));
    CHECK(panel.mute_status() == MuteStatus::Pending);
    run(panel, service, now, 500);
    CHECK(supervisor.calls == 1 && panel.mute_status() == MuteStatus::Accepted);
    CHECK(panel.led_state(now) == EquipmentState::RfMuted);
    // Out of service: the request is forgotten, so the next transmission is shown as such.
    source.report = report("DISARMED_READY", "MUTED");
    run(panel, service, now, 1500);
    CHECK(panel.led_state(now) == EquipmentState::Standby);
    source.report = report("TX_ACTIVE", "ACTIVE");
    run(panel, service, now, 1500);
    CHECK(panel.led_state(now) == EquipmentState::Transmitting);

    // Without an answer the order stays unconfirmed and is not sent again after the link returns.
    run(panel, service, now, 1000);
    CHECK(panel.mute(now));
    run(panel, service, now, 5000, false);
    CHECK(panel.mute_status() == MuteStatus::Unconfirmed);
    run(panel, service, now, 2000);
    CHECK(supervisor.calls == 1 && panel.mute_status() == MuteStatus::Unconfirmed);
    return 0;
}

int commands_on_the_service() {
    FakeSource source;
    FakeSupervisor supervisor;
    LinkService service(source, supervisor);
    const auto ask = [&](std::uint32_t id, const char* payload, std::uint8_t version = kProtocolVersion) {
        const std::vector<Frame> got = read(service.receive(frame_bytes(MessageType::Command, id, payload, version), 10));
        return got.size() == 1 && got[0].type == MessageType::CommandResult && got[0].command_id == id ? got[0].payload : std::string();
    };
    const std::string first = ask(5, "{\"action\":\"mute\"}");
    CHECK(first.find("\"accepted\"") != std::string::npos);
    CHECK(ask(5, "{\"action\":\"mute\"}") == first && supervisor.calls == 1);
    CHECK(ask(6, "{\"action\":\"arm\"}").find("\"rejected\"") != std::string::npos);
    CHECK(ask(7, "garbage").find("\"rejected\"") != std::string::npos);
    CHECK(ask(0, "{\"action\":\"mute\"}").find("\"rejected\"") != std::string::npos);
    CHECK(supervisor.calls == 1);
    // Another protocol version still gets the mute.
    CHECK(ask(8, "{\"action\":\"mute\"}", 9).find("\"accepted\"") != std::string::npos && supervisor.calls == 2);
    // A greeting starts a new session: the same identifier is a new order.
    service.receive(frame_bytes(MessageType::Hello, 0, ""), 20);
    CHECK(!ask(5, "{\"action\":\"mute\"}").empty() && supervisor.calls == 3);

    NoSupervisor none;
    LinkService alone(source, none);
    const std::vector<Frame> got = read(alone.receive(frame_bytes(MessageType::Command, 1, "{\"action\":\"mute\"}"), 0));
    CHECK(got.size() == 1 && got[0].payload.find("\"failed\"") != std::string::npos);
    return 0;
}

std::string answer(const std::string& data) { return "{\"request_id\":\"x\",\"status\":\"ok\",\"data\":" + data + "}"; }

int state_from_the_server() {
    const auto system = [](const char* health, const char* state, const char* rf) {
        return answer(std::string("{\"health\":\"") + health + "\",\"transmitter\":{\"state\":\"" + state + "\",\"rf_condition\":\"" + rf +
                      "\",\"transmit\":\"inhibited\",\"blockers\":[]},\"config_generation\":0,\"simulated\":true}");
    };
    const std::string readings = answer("{\"readings\":[{\"age_ms\":20},{\"age_ms\":900}]}");
    const std::string quiet = answer("{\"alarms\":[{\"severity\":\"CRITICAL\",\"active\":false}]}");

    StateReport r = report_from_server(system("ONLINE", "STOPPED", "MUTED"), readings, quiet);
    CHECK(r.state == "DISARMED_READY" && r.rf == "MUTED" && r.alarm == "NONE" && r.age_ms == 900);
    CHECK(panel_state(r, 0) == EquipmentState::Standby);
    CHECK(report_from_server(system("ONLINE", "READY_MUTED", "MUTED"), readings, quiet).state == "ARMED_MUTED");
    CHECK(report_from_server(system("ONLINE", "TX_ACTIVE", "ACTIVE"), readings, quiet).state == "TX_ACTIVE");
    CHECK(report_from_server(system("CRITICAL", "FAULT_MUTED", "FAULT-MUTED"), readings, quiet).alarm == "CRITICAL");
    r = report_from_server(system("ONLINE", "STOPPED", "MUTED"), readings,
                           answer("{\"alarms\":[{\"severity\":\"WARNING\",\"active\":true},{\"severity\":\"ERROR\",\"active\":true}]}"));
    CHECK(r.alarm == "ERROR" && panel_state(r, 0) == EquipmentState::Alarm);

    // Anything missing or not understood is unknown.
    const std::string good = system("ONLINE", "STOPPED", "MUTED");
    for (const StateReport& bad : {report_from_server("", readings, quiet), report_from_server(good, "", quiet),
                                   report_from_server(good, readings, ""), report_from_server(good, answer("{\"readings\":[]}"), quiet),
                                   report_from_server(good, answer("{\"readings\":[{\"quality\":\"UNAVAILABLE\"}]}"), quiet),
                                   report_from_server(system("UNKNOWN", "STOPPED", "MUTED"), readings, quiet),
                                   report_from_server(system("ONLINE", "NEW_STATE", "MUTED"), readings, quiet),
                                   report_from_server(good, readings, answer("{\"alarms\":[{\"severity\":\"BAD\",\"active\":true}]}")),
                                   report_from_server("{\"status\":\"error\",\"data\":{}}", readings, quiet)}) {
        CHECK(bad.state == "UNKNOWN" && panel_state(bad, 0) == EquipmentState::Unknown);
    }

    CachedSource cache;
    CHECK(panel_state(cache.get(0), 0) == EquipmentState::Unknown);
    cache.set(report("DISARMED_READY", "MUTED", "NONE", 900), 1000);
    CHECK(cache.get(3100).age_ms == 3000 && panel_state(cache.get(3100), 0) == EquipmentState::Standby);
    CHECK(panel_state(cache.get(3101), 0) == EquipmentState::Unknown);
    return 0;
}

// The display loop over a port whose other end is the service; `open` false loses the cable.
struct LoopPort final : SerialPort {
    LinkService& service;
    std::uint64_t& now;
    std::string waiting;
    bool open = true;
    bool full = false;
    LoopPort(LinkService& s, std::uint64_t& clock) : service(s), now(clock) {}
    std::size_t read(char* data, std::size_t size, std::uint32_t wait_ms) override {
        if (wait_ms > 0) {
            now += wait_ms;
            const std::string down = service.tick(now);
            waiting += open ? down : std::string();
        }
        const std::size_t n = std::min(size, waiting.size());
        waiting.copy(data, n);
        waiting.erase(0, n);
        return n;
    }
    bool write(std::string_view data) override {
        if (full) {
            return false;
        }
        if (open) {
            waiting += service.receive(data, now);
        }
        return true;
    }
};

int firmware_loop_follows_the_server() {
    std::uint64_t now = 0;
    const auto clock = [&now] { return now; };
    CachedSource cache;
    struct Cached final : StateSource {
        CachedSource& cache;
        explicit Cached(CachedSource& c) : cache(c) {}
        StateReport latest(std::uint64_t at) override { return cache.get(at); }
    } source(cache);
    SimulatedSupervisor sim;
    ChannelSupervisor supervisor(sim);
    LinkService service(source, supervisor);
    LoopPort port(service, now);
    PanelApp app(port);
    PanelView view;
    // Each second the server is read again, as the service does.
    const auto run_for = [&](std::uint64_t ms, const char* state, const char* rf) {
        for (const std::uint64_t end = now + ms; now < end;) {
            if (state != nullptr && now % 1000 < 20) {
                cache.set(report(state, rf), now);
            }
            view = app.step(clock, 20);
        }
    };
    CHECK(app.step(clock, 20).state == EquipmentState::Unknown);
    run_for(2000, "TX_ACTIVE", "ACTIVE");
    CHECK(view.linked && view.state == EquipmentState::Transmitting);
    run_for(2000, "DISARMED_READY", "MUTED");
    CHECK(view.state == EquipmentState::Standby);
    run_for(2000, "TX_ACTIVE", "ACTIVE");
    CHECK(app.link().mute(now));
    run_for(500, "TX_ACTIVE", "ACTIVE");
    CHECK(sim.muted && view.mute == MuteStatus::Completed && view.state == EquipmentState::RfMuted);
    // The server stops answering: the link stays, the state does not.
    run_for(4000, nullptr, nullptr);
    CHECK(view.linked && view.state == EquipmentState::Unknown);
    run_for(2000, "TX_ACTIVE", "ACTIVE");
    CHECK(view.state != EquipmentState::Unknown);
    port.open = false;
    run_for(3100, "TX_ACTIVE", "ACTIVE");
    CHECK(!view.linked && view.state == EquipmentState::Unknown);
    port.open = true;
    run_for(2000, "DISARMED_READY", "MUTED");
    CHECK(view.linked && view.state == EquipmentState::Standby);
    // Nobody reads the port: the bytes are dropped and the loop goes on.
    port.full = true;
    run_for(1500, "DISARMED_READY", "MUTED");
    CHECK(app.dropped_writes() > 0);
    CHECK(std::string(name_of(view.state)) == "standby" && std::string(name_of(view.mute)) == "completed");
    return 0;
}

int supervisor_interface() {
    CHECK(parse_supervisor_reply("{\"v\":1,\"status\":\"accepted\"}")->status == "accepted");
    CHECK(parse_supervisor_reply("{\"v\":1,\"status\":\"failed\",\"reason\":\"" + std::string(300, 'a') + "\"}")->reason.size() ==
          kSupervisorReasonMax);
    for (const char* bad : {"", "{}", "{\"status\":\"completed\"}", "{\"v\":2,\"status\":\"completed\"}", "{\"v\":1,\"status\":\"done\"}"}) {
        CHECK(!parse_supervisor_reply(bad));
    }
    CHECK(!parse_supervisor_reply(std::string(kSupervisorLineMax + 1, ' ')));

    FakeSource source;
    source.report = report("TX_ACTIVE", "ACTIVE");
    SimulatedSupervisor sim;
    ChannelSupervisor supervisor(sim);
    LinkService service(source, supervisor);
    const auto ask = [&](std::uint32_t id) {
        const std::vector<Frame> got = read(service.receive(frame_bytes(MessageType::Command, id, "{\"action\":\"mute\"}"), 10));
        return got.empty() ? std::string() : got[0].payload;
    };
    CHECK(ask(1).find("\"completed\"") != std::string::npos && sim.muted && sim.requests == 1);
    sim.mode = SimulatedSupervisor::Mode::Refuses;
    CHECK(ask(2).find("\"failed\"") != std::string::npos);
    sim.mode = SimulatedSupervisor::Mode::Unreachable;
    CHECK(ask(3).find("not reachable") != std::string::npos);
    // Asked and not answered: nothing is claimed, and a repeat of the order does not ask again.
    sim.mode = SimulatedSupervisor::Mode::Silent;
    const int before = sim.requests;
    CHECK(ask(4).empty() && ask(4).empty() && sim.requests == before + 1);
    sim.mode = SimulatedSupervisor::Mode::Garbage;
    CHECK(ask(5).empty());
    CHECK(sim.handle("{\"v\":1,\"action\":\"arm\"}") == "not an answer\n");
    sim.mode = SimulatedSupervisor::Mode::Normal;
    CHECK(sim.handle("{\"v\":1,\"action\":\"arm\"}").find("\"rejected\"") != std::string::npos);

    // On the display an unanswered order ends as unconfirmed.
    PanelLink panel;
    std::uint64_t now = 0;
    run(panel, service, now, 2000);
    sim.mode = SimulatedSupervisor::Mode::Silent;
    CHECK(panel.mute(now));
    run(panel, service, now, 4000);
    CHECK(panel.linked(now) && panel.mute_status() == MuteStatus::Unconfirmed);
    return 0;
}

struct FakeLists final : ListSource {
    ListKind wanted = ListKind::None;
    std::string answer;
    void want(ListKind kind) override { wanted = kind; }
    std::optional<std::string> body(ListKind kind, std::uint64_t) override {
        return kind == wanted && !answer.empty() ? std::optional<std::string>(answer) : std::nullopt;
    }
};

int lists_over_usb() {
    FakeSource source;
    FakeSupervisor supervisor;
    FakeLists lists;
    LinkService service(source, supervisor, &lists);
    PanelLink panel;
    std::uint64_t now = 0;
    run(panel, service, now, 2000);

    std::string alarms = "{\"status\":\"ok\",\"data\":{\"alarms\":[";
    for (int i = 0; i < 30; ++i) {
        alarms += std::string(i == 0 ? "" : ",") + "{\"alarm_id\":\"a" + std::to_string(i) +
                  "\",\"code\":\"C" + std::to_string(i) +
                  "\",\"severity\":\"CRITICAL\",\"updated_at\":\"2030-01-02T10:15:00Z\",\"active\":true}";
    }
    lists.answer = alarms + "]}}";
    panel.open_list(ListKind::Alarms, 8, now);
    CHECK(panel.list_state() == ListState::Waiting);
    run(panel, service, now, 500);
    CHECK(lists.wanted == ListKind::Alarms);
    CHECK(panel.list_state() == ListState::Ready && panel.list().offset == 8 && panel.list().total == 30);
    CHECK(panel.list().rows.size() == kScreenRows && panel.list().rows[0].title == "C8" && panel.list().rows[0].level == 2);
    CHECK(panel.list().rows[0].state == "2030-01-02T10:15");

    // The longest rows a page may hold still fit in one frame.
    ListPage full;
    full.kind = ListKind::Stations;
    full.total = 1000;
    ListRow row;
    row.id = row.title = row.text = row.state = row.chosen = std::string(kMaxRowText, 'x');
    full.rows.assign(kScreenRows, row);
    CHECK(to_json(full).size() <= kMaxPayload && page_from_json(to_json(full)));

    // No answer of the server: not available in 2 s, never an empty list.
    lists.answer.clear();
    panel.open_list(ListKind::Stations, 0, now);
    run(panel, service, now, 2500);
    CHECK(panel.list_state() == ListState::Unavailable && panel.list().rows.empty());

    // A list that cannot be read is not an empty one either.
    lists.answer = "{\"status\":\"ok\",\"data\":{}}";
    panel.open_list(ListKind::Inputs, 0, now);
    run(panel, service, now, 2500);
    CHECK(panel.list_state() == ListState::Unavailable);

    lists.answer = "{\"status\":\"ok\",\"data\":{\"streams\":[{\"id\":\"m\",\"name\":\"Main\",\"kind\":\"rtp\",\"address\":\"239.0.0.1\",\"state\":\"lost\"}]}}";
    panel.open_list(ListKind::Inputs, 0, now);
    run(panel, service, now, 500);
    CHECK(panel.list_state() == ListState::Ready && panel.list().rows.size() == 1 && panel.list().rows[0].level == 2);

    // Without the cable the rows go, and they come back after the greeting.
    run(panel, service, now, 5000, false);
    CHECK(panel.list_state() == ListState::Unavailable && panel.list().rows.empty());
    service.reset(now);
    run(panel, service, now, 3000);
    CHECK(panel.list_state() == ListState::Ready && panel.list().rows.size() == 1);

    panel.open_list(ListKind::None, 0, now);
    run(panel, service, now, 500);
    CHECK(lists.wanted == ListKind::None && panel.list_state() == ListState::Idle);

    // A service without lists says so.
    LinkService bare(source, supervisor);
    PanelLink other;
    run(other, bare, now, 2000);
    other.open_list(ListKind::Alarms, 0, now);
    run(other, bare, now, 500);
    CHECK(other.list_state() == ListState::Unavailable);
    CHECK(!parse_page_request("{\"list\":\"users\",\"offset\":0,\"limit\":20}"));
    CHECK(!parse_page_request("{\"list\":\"alarms\",\"offset\":-1,\"limit\":20}"));
    CHECK(parse_page_request("{\"list\":\"alarms\",\"offset\":0,\"limit\":500}")->limit == kMaxRows);
    return 0;
}

int configuration() {
    const LinkConfigResult r = parse_link_config("# comment\r\nlink.port=/dev/x\nserver.port = 9000\nserver.token_file=/run/t\nserver.poll_ms=500\n");
    CHECK(r.rejected == 0 && r.config.port == "/dev/x" && r.config.server_port == 9000 && r.config.poll_ms == 500);
    // The token never leaves this computer in clear text.
    const LinkConfigResult bad = parse_link_config("server.address=192.168.1.5\nserver.port=0\nserver.poll_ms=10000\nunknown=1\nnonsense\n");
    CHECK(bad.rejected == 5 && bad.config.server_address == "127.0.0.1" && bad.config.server_port == 8470);
    CHECK(r.config.supervisor_socket.empty() && r.config.supervisor_timeout_ms == 500);
    const LinkConfigResult sup = parse_link_config("supervisor.socket=/run/s.sock\nsupervisor.timeout_ms=200\n");
    CHECK(sup.rejected == 0 && sup.config.supervisor_socket == "/run/s.sock" && sup.config.supervisor_timeout_ms == 200);
    const LinkConfigResult worse = parse_link_config("supervisor.socket=relative\nsupervisor.socket=/" + std::string(120, 'a') +
                                                     "\nsupervisor.timeout_ms=5000\nsupervisor.timeout_ms=10\n");
    CHECK(worse.rejected == 4 && worse.config.supervisor_socket.empty() && worse.config.supervisor_timeout_ms == 500);
    return 0;
}

int settings_and_led_state() {
    FakeSource source;
    source.report = report("TX_ACTIVE", "ACTIVE");
    FakeSupervisor supervisor;
    std::uint64_t now = 0;

    // Without settings to give, nothing of the sort travels.
    {
        LinkService service(source, supervisor);
        PanelLink panel;
        run(panel, service, now, 2500);
        CHECK(panel.linked(now) && !panel.settings() && !service.leds() && !service.settings_applied());
    }

    PanelSettings wanted;
    wanted.brightness = 32;
    wanted.max_current_ma = 250;
    wanted.session_idle_s = 120;
    LinkService service(source, supervisor);
    service.give_settings(wanted);
    PanelLink panel;
    run(panel, service, now, 2500);
    CHECK(panel.settings() && *panel.settings() == wanted);
    CHECK(service.settings_applied() && !service.settings_refused());
    // no strip driver: the display says that nothing is lit, and the state it is showing
    CHECK(service.leds() && !service.leds()->driver && service.leds()->color == "off" && service.leds()->state == "transmitting");

    // with a driver: the figures of the strip, sent every second
    LedSimulator strip;
    LedConfig config;
    config.brightness = wanted.brightness;
    config.max_current_ma = wanted.max_current_ma;
    LedController leds(strip, config);
    leds.update(panel.led_state(now), static_cast<std::uint32_t>(now));
    panel.set_leds(led_report_of(panel.led_state(now), config, leds.last_current_ma()));
    run(panel, service, now, 1500);
    CHECK(service.leds()->driver && service.leds()->color == "white" && service.leds()->brightness == 32);
    CHECK(service.leds()->current_ma == leds.last_current_ma() && service.leds()->current_ma > 0);

    // the link lost: the settings stay, and they are given again with the next greeting
    run(panel, service, now, 5000, false);
    CHECK(panel.settings() && panel.settings()->brightness == 32);
    service.reset(now);
    CHECK(!service.settings_applied() && !service.leds());
    run(panel, service, now, 2500);
    CHECK(service.settings_applied());

    // a service that starts again while the display keeps its session gives them without a greeting
    LinkService again(source, supervisor);
    again.give_settings(wanted);
    run(panel, again, now, 3000);
    CHECK(again.settings_applied());

    // LED_STATE is not asked for: none is sent
    PanelSettings quiet = wanted;
    quiet.led_report = false;
    LinkService silent_leds(source, supervisor);
    silent_leds.give_settings(quiet);
    PanelLink other;
    run(other, silent_leds, now, 3000);
    CHECK(silent_leds.settings_applied() && !silent_leds.leds());

    // an older display drops CONFIG: it is offered a few times and then no more
    LinkService old(source, supervisor);
    old.give_settings(wanted);
    int offered = 0;
    for (const Frame& frame : read(old.receive(frame_bytes(MessageType::Hello, 0, ""), 0))) {
        offered += frame.type == MessageType::Config ? 1 : 0;
    }
    for (std::uint64_t at = 1000; at <= 20000; at += 1000) {
        old.receive(frame_bytes(MessageType::Ping, 0, ""), at);
        for (const Frame& frame : read(old.tick(at))) {
            offered += frame.type == MessageType::Config ? 1 : 0;
        }
    }
    CHECK(offered == kSettingsTries);
    return 0;
}

int settings_that_are_refused() {
    PanelSettings wanted;
    wanted.session_idle_s = 300;
    const std::string good = config_json(wanted);
    CHECK(parse_config(good) && *parse_config(good) == wanted);
    CHECK(parse_config(config_json(PanelSettings())) && parse_config(config_json(PanelSettings()))->session_idle_s == 0);
    // another version, a value out of range, a value that does not match the CRC, or nothing at all
    const auto changed = [&good](const std::string& from, const std::string& to) {
        std::string out = good;
        out.replace(out.find(from), from.size(), to);
        return out;
    };
    for (const std::string& bad : {changed("\"version\":1", "\"version\":2"), changed("\"max_current_ma\":400", "\"max_current_ma\":401"),
                                   changed("\"brightness\":64", "\"brightness\":65"), changed("\"session_idle_s\":300", "\"session_idle_s\":5"),
                                   changed("\"enabled\":true", "\"enabled\":1"), std::string("{}"), std::string("")}) {
        CHECK(!parse_config(bad));
    }
    PanelLink panel;
    panel.receive(frame_bytes(MessageType::HelloAck, 0, "{\"protocol\":1}"), 10);
    panel.receive(frame_bytes(MessageType::Config, 0, changed("\"brightness\":64", "\"brightness\":65")), 10);
    CHECK(!panel.settings());
    bool refused = false;
    for (const Frame& frame : read(panel.tick(20))) {
        refused = refused || (frame.type == MessageType::Config && frame.payload.find("\"applied\":false") != std::string::npos);
    }
    CHECK(refused);

    const LinkConfigResult r = parse_link_config("panel.session_idle_s=600\nled.enabled=0\nled.brightness=20\nled.max_current_ma=100\nled.report=0\n");
    CHECK(r.rejected == 0 && r.config.send_settings && r.config.panel.session_idle_s == 600 && !r.config.panel.led_enabled);
    CHECK(r.config.panel.brightness == 20 && r.config.panel.max_current_ma == 100 && !r.config.panel.led_report);
    CHECK(!parse_link_config("panel.config=0\n").config.send_settings);
    const LinkConfigResult bad = parse_link_config("panel.session_idle_s=30\nled.max_current_ma=401\nled.max_current_ma=0\nled.brightness=256\n");
    CHECK(bad.rejected == 4 && bad.config.panel == PanelSettings());
    CHECK(!parse_led_state("{\"state\":\"standby\"}"));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    struct Case {
        const char* name;
        int (*run)();
    };
    const Case cases[] = {{"frame_format", frame_format},           {"noise_and_cuts", noise_and_cuts},
                          {"json_reader", json_reader},             {"view_of_each_state", view_of_each_state},
                          {"data_older_than_3_s", data_older_than_3_s}, {"session_on_a_simulated_port", session_on_a_simulated_port},
                          {"mute_orders", mute_orders},             {"commands_on_the_service", commands_on_the_service},
                          {"state_from_the_server", state_from_the_server}, {"configuration", configuration},
                          {"firmware_loop_follows_the_server", firmware_loop_follows_the_server},
                          {"supervisor_interface", supervisor_interface},
                          {"lists_over_usb", lists_over_usb},
                          {"settings_and_led_state", settings_and_led_state},
                          {"settings_that_are_refused", settings_that_are_refused}};
    const std::string wanted = argc > 1 ? argv[1] : "";
    int ran = 0;
    for (const Case& c : cases) {
        if (wanted.empty() || wanted == c.name) {
            ++ran;
            if (c.run() != 0) {
                std::printf("case %s\n", c.name);
                return 1;
            }
        }
    }
    return ran > 0 ? 0 : 1;
}
