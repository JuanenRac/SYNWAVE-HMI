// =============================================================================
// SYNWAVE - tests/test_led.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "led_driver.hpp"

#include <cstdio>
#include <string>

#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (false)

using namespace synwave::hmi;

static LedConfig small_config() {
    LedConfig c;
    c.led_count = 5;
    c.brightness = 255;
    c.max_current_ma = 1000;
    return c;
}

static bool all_equal(const std::vector<Rgb>& f, Rgb c) {
    for (const Rgb& p : f) {
        if (p != c) {
            return false;
        }
    }
    return !f.empty();
}

static int test_effect_model() {
    const LedConfig c = small_config();
    // Transmitting: solid white. Standby: solid silver.
    CHECK(all_equal(render_frame(EquipmentState::Transmitting, 0, c).frame, kWhite));
    CHECK(all_equal(render_frame(EquipmentState::Transmitting, 777, c).frame, kWhite));
    CHECK(all_equal(render_frame(EquipmentState::Standby, 123, c).frame, kSilver));
    // Alarm: red blinking, on in the first half of the period and off in the second.
    CHECK(all_equal(render_frame(EquipmentState::Alarm, 0, c).frame, kRed));
    CHECK(all_equal(render_frame(EquipmentState::Alarm, 249, c).frame, kRed));
    CHECK(all_equal(render_frame(EquipmentState::Alarm, 250, c).frame, kBlack));
    CHECK(all_equal(render_frame(EquipmentState::Alarm, 500, c).frame, kRed));
    // Only SYNWAVE colours: white, silver, red, black (and scaled copies of them).
    const Rgb a = render_frame(EquipmentState::Alarm, 0, c).frame[0];
    CHECK(a.g == 0 && a.b == 0);
    // RF mute: silver breathing, dark at the start, brightest in the middle, never red.
    CHECK(all_equal(render_frame(EquipmentState::RfMuted, 0, c).frame, kBlack));
    const Rgb mid = render_frame(EquipmentState::RfMuted, 1500, c).frame[0];
    CHECK(mid == kSilver);
    const Rgb q = render_frame(EquipmentState::RfMuted, 750, c).frame[0];
    CHECK(q.r == q.g && q.g == q.b && q.r > 0 && q.r < kSilver.r);
    // Each state has a different look from the others at the same moment.
    CHECK(effect_for(EquipmentState::Transmitting).color != effect_for(EquipmentState::Alarm).color);
    CHECK(effect_for(EquipmentState::Unknown).pattern != effect_for(EquipmentState::Standby).pattern);
    return 0;
}

static int test_breathe_is_triangle() {
    const LedConfig c = small_config();
    std::uint8_t prev = 0;
    for (std::uint32_t t = 0; t <= 1500; t += 50) {
        const std::uint8_t v = render_frame(EquipmentState::RfMuted, t, c).frame[0].r;
        CHECK(v >= prev);
        prev = v;
    }
    for (std::uint32_t t = 1500; t < 3000; t += 50) {
        const std::uint8_t v = render_frame(EquipmentState::RfMuted, t, c).frame[0].r;
        CHECK(v <= prev);
        prev = v;
    }
    return 0;
}

static int test_unknown_chase() {
    LedConfig c = small_config();
    c.led_count = 16;
    const RenderResult r = render_frame(EquipmentState::Unknown, 0, c);
    int full = 0;
    for (const Rgb& p : r.frame) {
        if (p == kSilver) {
            ++full;
        }
    }
    CHECK(full == 1);
    CHECK(r.frame[0] == kSilver);
    // 2000 ms / 8 = 250 ms per step: the head moves one LED.
    CHECK(render_frame(EquipmentState::Unknown, 250, c).frame[1] == kSilver);
    return 0;
}

static int test_current_estimate() {
    CHECK(estimate_current_ma({}) == 0);
    CHECK(estimate_current_ma(std::vector<Rgb>(10, kBlack)) == 10);                      // idle only
    CHECK(estimate_current_ma(std::vector<Rgb>(1, kWhite)) == 60 + 1);                   // 3 channels x 20 mA
    CHECK(estimate_current_ma(std::vector<Rgb>(1, kRed)) == 20 + 1);
    CHECK(estimate_current_ma(std::vector<Rgb>(56, kWhite)) == 56 * 60 + 56);
    // Rounded up: one channel at level 1 still counts 1 mA.
    CHECK(estimate_current_ma(std::vector<Rgb>(1, Rgb{1, 0, 0})) == 1 + 1);
    return 0;
}

static int test_default_is_conservative() {
    const LedConfig c;
    CHECK(c.led_count == 56);
    CHECK(c.max_current_ma == 500);
    CHECK(c.brightness == 64);
    CHECK(c.data_gpio == 4);
    CHECK(c.enabled);
    // Full white on all 56 LEDs at the default brightness would exceed 0.5 A: the limit has to act.
    const RenderResult r = render_frame(EquipmentState::Transmitting, 0, c);
    CHECK(r.frame.size() == 56);
    CHECK(r.limited);
    CHECK(!r.over_budget);
    CHECK(r.current_ma <= 500);
    CHECK(r.current_ma > 400);  // the limiter keeps as much light as it may, it does not switch off
    return 0;
}

static int test_current_limit_always_holds() {
    const std::uint8_t levels[] = {0, 1, 64, 128, 254, 255};
    const EquipmentState states[] = {EquipmentState::Unknown, EquipmentState::Standby, EquipmentState::Transmitting,
                                     EquipmentState::RfMuted, EquipmentState::Alarm};
    const std::uint16_t limits[] = {100, 300, 500, 1000};
    for (std::uint8_t b : levels) {
        for (std::uint16_t lim : limits) {
            LedConfig c;
            c.brightness = b;
            c.max_current_ma = lim;
            for (EquipmentState s : states) {
                for (std::uint32_t t = 0; t < 7000; t += 37) {
                    const RenderResult r = render_frame(s, t, c);
                    CHECK(r.frame.size() == 56);
                    CHECK(r.current_ma == estimate_current_ma(r.frame));
                    CHECK(r.current_ma <= lim);
                }
            }
        }
    }
    return 0;
}

static int test_brightness() {
    LedConfig c = small_config();
    c.brightness = 0;
    CHECK(all_equal(render_frame(EquipmentState::Transmitting, 0, c).frame, kBlack));
    c.brightness = 128;
    const Rgb half = render_frame(EquipmentState::Transmitting, 0, c).frame[0];
    CHECK(half.r > 100 && half.r < 130);
    c.brightness = 255;
    CHECK(render_frame(EquipmentState::Transmitting, 0, c).frame[0] == kWhite);
    return 0;
}

static int test_disabled_and_budget() {
    LedConfig c = small_config();
    c.enabled = false;
    CHECK(all_equal(render_frame(EquipmentState::Alarm, 0, c).frame, kBlack));
    // A limit below the idle current of the strips cannot be met: everything off and it is reported.
    LedConfig d;
    d.max_current_ma = 10;
    const RenderResult r = render_frame(EquipmentState::Transmitting, 0, d);
    CHECK(all_equal(r.frame, kBlack));
    CHECK(r.over_budget);
    CHECK(r.limited);
    // The number of LEDs is capped.
    LedConfig e;
    e.led_count = 1000;
    CHECK(render_frame(EquipmentState::Standby, 0, e).frame.size() == kLedCountMax);
    return 0;
}

static int test_config_parse() {
    const LedConfigResult r = parse_led_config(
        "# front LEDs\n"
        "led.count = 40\n"
        "led.brightness=100\r\n"
        "\n"
        "led.max_current_ma=300\n"
        "led.data_gpio=4\n"
        "led.enabled=0\n");
    CHECK(r.applied == 5 && r.rejected == 0);
    CHECK(r.config.led_count == 40 && r.config.brightness == 100 && r.config.max_current_ma == 300);
    CHECK(r.config.data_gpio == 4 && !r.config.enabled);
    // No trailing newline.
    CHECK(parse_led_config("led.brightness=7").config.brightness == 7);
    // Empty text keeps every default.
    const LedConfigResult e = parse_led_config("");
    CHECK(e.applied == 0 && e.rejected == 0 && e.config.max_current_ma == 500);
    return 0;
}

static int test_config_rejects() {
    // Unknown key, no equal sign, not a number, negative, above the ceiling, zero LEDs, pin out of range.
    const char* bad[] = {"led.unknown=1", "led.brightness", "led.brightness=abc", "led.brightness=-1",
                         "led.brightness=256", "led.max_current_ma=1001", "led.count=0", "led.count=257",
                         "led.data_gpio=55", "led.enabled=2", "led.count=", "led.count=1234567"};
    for (const char* line : bad) {
        const LedConfigResult r = parse_led_config(line);
        CHECK(r.rejected == 1);
        CHECK(r.applied == 0);
        CHECK(r.config.led_count == 56 && r.config.brightness == 64 && r.config.max_current_ma == 500);
    }
    // The ceiling itself is accepted.
    CHECK(parse_led_config("led.max_current_ma=1000").config.max_current_ma == 1000);
    // A bad line does not stop the good ones.
    const LedConfigResult m = parse_led_config("led.count=oops\nled.brightness=9\n");
    CHECK(m.rejected == 1 && m.applied == 1 && m.config.brightness == 9);
    return 0;
}

static int test_encode_grb() {
    const std::vector<std::uint8_t> b = encode_grb({Rgb{1, 2, 3}, Rgb{4, 5, 6}});
    CHECK(b.size() == 6);
    CHECK(b[0] == 2 && b[1] == 1 && b[2] == 3 && b[3] == 5 && b[4] == 4 && b[5] == 6);
    CHECK(encode_grb({}).empty());
    return 0;
}

static int test_controller() {
    LedSimulator sim;
    LedConfig c = small_config();
    LedController ctl(sim, c);
    CHECK(ctl.update(EquipmentState::Transmitting, 0) == LedStatus::Ok);
    CHECK(sim.shown() == 1 && all_equal(sim.last(), kWhite));
    // Same frame: nothing is sent again.
    CHECK(ctl.update(EquipmentState::Transmitting, 100) == LedStatus::Unchanged);
    CHECK(sim.calls() == 1);
    // State change: a new frame goes out.
    CHECK(ctl.update(EquipmentState::Alarm, 100) == LedStatus::Ok);
    CHECK(all_equal(sim.last(), kRed));
    // A failed send is reported and retried even if the frame is the same.
    sim.set_fail(true);
    CHECK(ctl.update(EquipmentState::Alarm, 200) == LedStatus::Unchanged);
    CHECK(ctl.update(EquipmentState::Standby, 300) == LedStatus::DriverFailed);
    CHECK(all_equal(sim.last(), kRed));  // the strip keeps the last good frame
    CHECK(ctl.update(EquipmentState::Standby, 301) == LedStatus::DriverFailed);
    sim.set_fail(false);
    CHECK(ctl.update(EquipmentState::Standby, 302) == LedStatus::Ok);
    CHECK(all_equal(sim.last(), kSilver));
    // The estimate and the limit flag of the last frame are readable.
    CHECK(ctl.last_current_ma() == 5 + (5 * 3 * 192 * 20 + 254) / 255);
    CHECK(!ctl.last_limited());
    LedConfig tight = small_config();
    tight.max_current_ma = 50;
    LedSimulator sim2;
    LedController ctl2(sim2, tight);
    CHECK(ctl2.update(EquipmentState::Transmitting, 0) == LedStatus::Ok);
    CHECK(ctl2.last_limited() && ctl2.last_current_ma() <= 50);
    CHECK(estimate_current_ma(sim2.last()) <= 50);
    return 0;
}

int main() {
    int rc = 0;
    rc |= test_effect_model();
    rc |= test_breathe_is_triangle();
    rc |= test_unknown_chase();
    rc |= test_current_estimate();
    rc |= test_default_is_conservative();
    rc |= test_current_limit_always_holds();
    rc |= test_brightness();
    rc |= test_disabled_and_budget();
    rc |= test_config_parse();
    rc |= test_config_rejects();
    rc |= test_encode_grb();
    rc |= test_controller();
    if (rc == 0) {
        std::printf("led tests passed\n");
    }
    return rc;
}
