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
    CHECK(c.max_current_ma == 400);
    CHECK(c.brightness == 64);
    CHECK(c.data_gpio == 4);
    CHECK(c.enabled);
    // Full white on all 56 LEDs at the default brightness would exceed 0.4 A: the limit has to act.
    const RenderResult r = render_frame(EquipmentState::Transmitting, 0, c);
    CHECK(r.frame.size() == 56);
    CHECK(r.limited);
    CHECK(!r.over_budget);
    CHECK(r.current_ma <= 400);
    CHECK(r.current_ma > 300);  // the limiter keeps as much light as it may, it does not switch off
    return 0;
}

static int test_current_limit_always_holds() {
    const std::uint8_t levels[] = {0, 1, 64, 128, 254, 255};
    const EquipmentState states[] = {EquipmentState::Unknown, EquipmentState::Standby, EquipmentState::Transmitting,
                                     EquipmentState::RfMuted, EquipmentState::Alarm};
    const std::uint16_t limits[] = {100, 200, 300, 400};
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
    CHECK(e.applied == 0 && e.rejected == 0 && e.config.max_current_ma == 400);
    return 0;
}

static int test_config_rejects() {
    // Unknown key, no equal sign, not a number, negative, above the ceiling, zero LEDs, pin out of range.
    const char* bad[] = {"led.unknown=1", "led.brightness", "led.brightness=abc", "led.brightness=-1",
                         "led.brightness=256", "led.max_current_ma=401", "led.max_current_ma=500", "led.count=0", "led.count=257",
                         "led.data_gpio=55", "led.enabled=2", "led.count=", "led.count=1234567"};
    for (const char* line : bad) {
        const LedConfigResult r = parse_led_config(line);
        CHECK(r.rejected == 1);
        CHECK(r.applied == 0);
        CHECK(r.config.led_count == 56 && r.config.brightness == 64 && r.config.max_current_ma == 400);
    }
    // The ceiling itself is accepted.
    CHECK(parse_led_config("led.max_current_ma=400").applied == 1);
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

// ---- Coverage gaps: tiny strips, zero limit, disabled strip, controller flags, time wrap, config keys ----

static bool is_default_config(const LedConfig& c) {
    return c.enabled && c.led_count == 56 && c.brightness == 64 && c.max_current_ma == 400 && c.data_gpio == 4;
}

static const EquipmentState kAllStates[] = {EquipmentState::Unknown, EquipmentState::Standby,
                                            EquipmentState::Transmitting, EquipmentState::RfMuted,
                                            EquipmentState::Alarm};

static int test_gap_tiny_strips() {
    // No LEDs at all: every state, including the chase (which divides by the LED count), gives an empty frame.
    LedConfig zero = small_config();
    zero.led_count = 0;
    for (EquipmentState s : kAllStates) {
        for (std::uint32_t t = 0; t < 5000; t += 250) {
            const RenderResult r = render_frame(s, t, zero);
            CHECK(r.frame.empty());
            CHECK(r.current_ma == 0);
            CHECK(!r.limited);
            CHECK(!r.over_budget);
        }
    }
    // A controller with no LEDs sends one empty frame and then nothing.
    LedSimulator sim;
    LedController ctl(sim, zero);
    CHECK(ctl.update(EquipmentState::Unknown, 0) == LedStatus::Ok);
    CHECK(sim.last().empty());
    CHECK(ctl.update(EquipmentState::Unknown, 250) == LedStatus::Unchanged);
    CHECK(sim.calls() == 1);

    // One LED: the chase head is always on it.
    LedConfig one = small_config();
    one.led_count = 1;
    for (std::uint32_t t = 0; t < 5000; t += 50) {
        const RenderResult r = render_frame(EquipmentState::Unknown, t, one);
        CHECK(r.frame.size() == 1);
        CHECK(r.frame[0] == kSilver);
    }
    // Two LEDs: the head alternates and the other LED shows the dimmer tail (96/255 of the head).
    LedConfig two = small_config();
    two.led_count = 2;
    const RenderResult a = render_frame(EquipmentState::Unknown, 0, two);
    CHECK(a.frame.size() == 2);
    CHECK(a.frame[0] == kSilver);
    CHECK((a.frame[1] == Rgb{72, 72, 72}));
    const RenderResult b = render_frame(EquipmentState::Unknown, 250, two);
    CHECK(b.frame[1] == kSilver);
    CHECK((b.frame[0] == Rgb{72, 72, 72}));
    return 0;
}

static int test_config_rejects_zero_current() {
    // 0 mA would switch every LED off and report the strip over budget: it is refused, the default stays.
    const LedConfigResult z = parse_led_config("led.max_current_ma=0");
    CHECK(z.applied == 0 && z.rejected == 1 && z.config.max_current_ma == 400);
    CHECK(z.first_error != nullptr && std::string(z.first_error).find("between 1 and 400") != std::string::npos);
    CHECK(parse_led_config("led.count=7").first_error == nullptr);
    // A rejected 0 does not undo an earlier valid value, and 1 mA is the smallest accepted limit.
    const LedConfigResult after = parse_led_config("led.max_current_ma=300\nled.max_current_ma=0\n");
    CHECK(after.applied == 1 && after.rejected == 1 && after.config.max_current_ma == 300);
    const LedConfigResult one = parse_led_config("led.max_current_ma=1");
    CHECK(one.applied == 1 && one.rejected == 0 && one.config.max_current_ma == 1);
    // The strip-disabled flag does not change the budget check: over_budget is computed anyway.
    LedConfig off;
    off.enabled = false;
    off.max_current_ma = 1;
    CHECK(render_frame(EquipmentState::Transmitting, 0, off).over_budget);
    return 0;
}

static int test_config_rejects_usb_pins() {
    // GPIO24/25 are the native USB port: taking one of them would cut the display off from the compute module.
    for (const char* line : {"led.data_gpio=24", "led.data_gpio=25"}) {
        const LedConfigResult r = parse_led_config(line);
        CHECK(r.applied == 0 && r.rejected == 1 && r.config.data_gpio == 4);
        CHECK(r.first_error != nullptr && std::string(r.first_error).find("USB") != std::string::npos);
    }
    CHECK(parse_led_config("led.data_gpio=23").config.data_gpio == 23);
    CHECK(parse_led_config("led.data_gpio=26").config.data_gpio == 26);
    return 0;
}

static int test_gap_zero_current_limit() {
    // A limit of 0 mA can never be met by a strip with LEDs (each one idles at 1 mA): all dark and reported.
    LedConfig c;
    c.max_current_ma = 0;
    const std::uint32_t times[] = {0, 250, 500, 750, 1500, 2000};
    for (EquipmentState s : kAllStates) {
        for (std::uint32_t t : times) {
            const RenderResult r = render_frame(s, t, c);
            CHECK(r.frame.size() == 56);
            CHECK(all_equal(r.frame, kBlack));
            CHECK(r.current_ma == 56);
            CHECK(r.limited);
            CHECK(r.over_budget);
        }
    }
    // With no LEDs there is nothing to draw: 0 mA is within a 0 mA limit.
    LedConfig none;
    none.led_count = 0;
    none.max_current_ma = 0;
    CHECK(!render_frame(EquipmentState::Transmitting, 0, none).over_budget);
    // A limit equal to the idle current is met with every LED off; one below it is not.
    LedConfig edge = small_config();
    edge.max_current_ma = 5;
    const RenderResult ok = render_frame(EquipmentState::Transmitting, 0, edge);
    CHECK(all_equal(ok.frame, kBlack));
    CHECK(ok.current_ma == 5);
    CHECK(ok.limited);
    CHECK(!ok.over_budget);
    edge.max_current_ma = 4;
    CHECK(render_frame(EquipmentState::Transmitting, 0, edge).over_budget);
    // The configuration file cannot ask for 0 mA: the parser rejects it and keeps the default.
    const LedConfigResult p = parse_led_config("led.max_current_ma=0");
    CHECK(p.applied == 0 && p.rejected == 1 && p.config.max_current_ma == 400);
    // The controller reports it too.
    LedSimulator sim;
    LedController ctl(sim, c);
    CHECK(ctl.update(EquipmentState::Transmitting, 0) == LedStatus::Ok);
    CHECK(all_equal(sim.last(), kBlack));
    CHECK(ctl.last_limited());
    CHECK(ctl.last_current_ma() == 56);
    return 0;
}

static int test_gap_disabled_over_budget() {
    // A disabled strip is dark but its LEDs still idle, so the budget check still applies to the idle current.
    LedConfig c;
    c.enabled = false;
    c.max_current_ma = 10;
    for (EquipmentState s : kAllStates) {
        const RenderResult r = render_frame(s, 0, c);
        CHECK(all_equal(r.frame, kBlack));
        CHECK(r.current_ma == 56);
        CHECK(r.over_budget);
        CHECK(!r.limited);  // the limiter did not have to lower anything
    }
    c.max_current_ma = 55;
    CHECK(render_frame(EquipmentState::Alarm, 0, c).over_budget);
    c.max_current_ma = 56;
    CHECK(!render_frame(EquipmentState::Alarm, 0, c).over_budget);
    // Disabled with no LEDs: nothing idles, so even a 0 mA limit holds.
    LedConfig none;
    none.enabled = false;
    none.led_count = 0;
    none.max_current_ma = 0;
    const RenderResult r = render_frame(EquipmentState::Alarm, 0, none);
    CHECK(r.frame.empty());
    CHECK(!r.over_budget);
    return 0;
}

static int test_gap_last_limited_after_unchanged() {
    // Five LEDs, 50 mA: red at full level (105 mA) has to be limited, the dark half of the blink (5 mA) does not.
    LedConfig tight = small_config();
    tight.max_current_ma = 50;
    LedSimulator sim;
    LedController ctl(sim, tight);
    CHECK(ctl.update(EquipmentState::Alarm, 0) == LedStatus::Ok);
    CHECK(ctl.last_limited());
    const std::uint32_t lit_ma = ctl.last_current_ma();
    CHECK(lit_ma <= 50 && lit_ma > 5);
    // Same frame again: nothing is sent and the flag and the estimate stay those of the frame on the strip.
    CHECK(ctl.update(EquipmentState::Alarm, 100) == LedStatus::Unchanged);
    CHECK(ctl.last_limited());
    CHECK(ctl.last_current_ma() == lit_ma);
    CHECK(sim.calls() == 1);
    // Dark half of the blink: a new frame, not limited, idle current only.
    CHECK(ctl.update(EquipmentState::Alarm, 250) == LedStatus::Ok);
    CHECK(!ctl.last_limited());
    CHECK(ctl.last_current_ma() == 5);
    CHECK(ctl.update(EquipmentState::Alarm, 300) == LedStatus::Unchanged);
    CHECK(!ctl.last_limited());
    CHECK(ctl.last_current_ma() == 5);
    CHECK(sim.calls() == 2);
    // Lit again.
    CHECK(ctl.update(EquipmentState::Alarm, 500) == LedStatus::Ok);
    CHECK(ctl.last_limited());
    CHECK(ctl.last_current_ma() == lit_ma);
    // A failed send still reports the flag and the estimate of the frame that was rendered.
    LedSimulator broken;
    broken.set_fail(true);
    LedController failing(broken, tight);
    CHECK(failing.update(EquipmentState::Alarm, 0) == LedStatus::DriverFailed);
    CHECK(failing.last_limited());
    CHECK(failing.last_current_ma() == lit_ma);
    return 0;
}

static int test_gap_time_near_wrap() {
    const std::uint32_t kMax = 0xFFFFFFFFu;
    // 4294967295 mod 500 = 295, mod 3000 = 2295, and 4294967295 / 250 = 17179869 (head = 17179869 mod n).
    const LedConfig c = small_config();
    CHECK(render_frame(EquipmentState::Alarm, kMax, c).frame == render_frame(EquipmentState::Alarm, 295, c).frame);
    CHECK(all_equal(render_frame(EquipmentState::Alarm, kMax, c).frame, kBlack));  // 295 is in the off half
    CHECK(render_frame(EquipmentState::RfMuted, kMax, c).frame ==
          render_frame(EquipmentState::RfMuted, 2295, c).frame);
    CHECK(all_equal(render_frame(EquipmentState::Transmitting, kMax, c).frame, kWhite));
    CHECK(all_equal(render_frame(EquipmentState::Standby, kMax, c).frame, kSilver));
    // Chase: 17179869 mod 16 = 13 and 17179869 mod 7 = 0 (7 x 2454267 = 17179869).
    LedConfig c16 = small_config();
    c16.led_count = 16;
    const RenderResult h = render_frame(EquipmentState::Unknown, kMax, c16);
    CHECK(h.frame.size() == 16);
    CHECK(h.frame[13] == kSilver);
    CHECK(h.frame == render_frame(EquipmentState::Unknown, 13 * 250, c16).frame);
    LedConfig c7 = small_config();
    c7.led_count = 7;
    const RenderResult g = render_frame(EquipmentState::Unknown, kMax, c7);
    CHECK(g.frame.size() == 7);
    CHECK(g.frame[0] == kSilver);
    CHECK(g.frame == render_frame(EquipmentState::Unknown, 0, c7).frame);
    // Sweep of the last 5000 ms before the wrap, default strip: size, estimate and limit always hold.
    const LedConfig d;
    for (EquipmentState s : kAllStates) {
        for (std::uint32_t k = 0; k <= 5000; k += 37) {
            const RenderResult r = render_frame(s, kMax - k, d);
            CHECK(r.frame.size() == 56);
            CHECK(r.current_ma == estimate_current_ma(r.frame));
            CHECK(r.current_ma <= d.max_current_ma);
        }
    }
    // The controller goes through the wrap without a phase jump: the clock keeps counting (see the next test),
    // so tick 0 after the wrap is 2^32 ms, which is 296 mod 500 and still in the dark half of the blink.
    LedSimulator sim;
    LedController ctl(sim, c);
    CHECK(ctl.update(EquipmentState::Alarm, kMax) == LedStatus::Ok);
    CHECK(all_equal(sim.last(), kBlack));
    CHECK(ctl.update(EquipmentState::Alarm, 0) == LedStatus::Unchanged);
    CHECK(all_equal(sim.last(), kBlack));
    return 0;
}

static int test_clock_wrap_keeps_phase() {
    // A 32-bit tick wraps every 4294967296 ms, which is not a multiple of the pattern periods, so a wrap used to
    // restart the phase. The extended clock continues the count instead.
    ExtendedClock clk;
    CHECK(clk.extend(10) == 10);
    CHECK(clk.extend(0xFFFFFFFFu) == 0xFFFFFFFFull);
    CHECK(clk.extend(0) == 0x100000000ull);
    CHECK(clk.extend(5) == 0x100000005ull);
    CHECK(clk.extend(0xFFFFFFFFu) == 0x1FFFFFFFFull);
    CHECK(clk.extend(1) == 0x200000001ull);
    // Same time from the same state gives the same frame on both sides of the wrap, i.e. it follows the 64-bit time.
    const LedConfig c = small_config();
    const std::uint64_t wrapped = 0x100000000ull;  // tick 0 after the first wrap
    CHECK(render_frame(EquipmentState::Alarm, wrapped, c).frame == render_frame(EquipmentState::Alarm, wrapped % 500, c).frame);
    // Alarm period 500 ms: 4294967295 mod 500 = 295 (dark) and the next millisecond is 296 (dark) - no jump to lit.
    LedSimulator sim;
    LedController ctl(sim, c);
    CHECK(ctl.update(EquipmentState::Alarm, 0xFFFFFFFFu) == LedStatus::Ok);
    CHECK(all_equal(sim.last(), kBlack));
    CHECK(ctl.update(EquipmentState::Alarm, 0) == LedStatus::Unchanged);
    // 500 ms after the wrap the blink is lit again, in step with where it would have been without the wrap.
    CHECK(ctl.update(EquipmentState::Alarm, 204) == LedStatus::Ok);  // 2^32 + 204 = 500 * k + 0
    CHECK(all_equal(sim.last(), kRed));
    return 0;
}

static int test_gap_config_keys() {
    // The same key twice: the last valid value wins and both lines count as applied.
    const LedConfigResult dup = parse_led_config("led.brightness=10\nled.brightness=20\n");
    CHECK(dup.applied == 2 && dup.rejected == 0 && dup.config.brightness == 20);
    // A bad second line does not undo the first one.
    const LedConfigResult dupbad = parse_led_config("led.brightness=10\nled.brightness=abc\n");
    CHECK(dupbad.applied == 1 && dupbad.rejected == 1 && dupbad.config.brightness == 10);
    const LedConfigResult dupceil = parse_led_config("led.count=40\nled.count=999\nled.count=0\n");
    CHECK(dupceil.applied == 1 && dupceil.rejected == 2 && dupceil.config.led_count == 40);
    // Empty key, empty key and value, empty value of every key: rejected, defaults kept.
    const char* empty[] = {"=5", " = 5", "=", "\t=\t", "led.enabled=", "led.brightness=", "led.max_current_ma=",
                           "led.data_gpio=", "led.count=   "};
    for (const char* line : empty) {
        const LedConfigResult r = parse_led_config(line);
        CHECK(r.applied == 0);
        CHECK(r.rejected == 1);
        CHECK(is_default_config(r.config));
    }
    // Keys are exact: case, inner spaces, a doubled equal sign, trailing text and inline comments are rejected.
    const char* exact[] = {"LED.COUNT=5", "led .count=5", "led.count==5", "led.count=5=6", "led.count=5 # five",
                           "led.count=+5", "led.count=5.0", "led.count 5"};
    for (const char* line : exact) {
        const LedConfigResult r = parse_led_config(line);
        CHECK(r.applied == 0);
        CHECK(r.rejected == 1);
        CHECK(is_default_config(r.config));
    }
    // Spaces and tabs around the key, the equal sign and the value are fine.
    const LedConfigResult sp = parse_led_config("  led.count\t=\t7  \n");
    CHECK(sp.applied == 1 && sp.rejected == 0 && sp.config.led_count == 7);
    // Blank lines, whitespace-only lines and indented comments are ignored and not counted.
    const LedConfigResult blank = parse_led_config("   \n  # led.count=3\n\t\n\r\n\n");
    CHECK(blank.applied == 0 && blank.rejected == 0 && is_default_config(blank.config));
    // A bad empty-key line at the very end (no newline) still counts once.
    const LedConfigResult tail = parse_led_config("led.count=7\n=");
    CHECK(tail.applied == 1 && tail.rejected == 1 && tail.config.led_count == 7);
    return 0;
}

struct TestCase {
    const char* name;
    int (*run)();
};

static const TestCase kCases[] = {
    {"effect_model", test_effect_model},
    {"breathe_is_triangle", test_breathe_is_triangle},
    {"unknown_chase", test_unknown_chase},
    {"current_estimate", test_current_estimate},
    {"default_is_conservative", test_default_is_conservative},
    {"current_limit_always_holds", test_current_limit_always_holds},
    {"brightness", test_brightness},
    {"disabled_and_budget", test_disabled_and_budget},
    {"config_parse", test_config_parse},
    {"config_rejects", test_config_rejects},
    {"encode_grb", test_encode_grb},
    {"controller", test_controller},
    {"gap_tiny_strips", test_gap_tiny_strips},
    {"config_rejects_zero_current", test_config_rejects_zero_current},
    {"config_rejects_usb_pins", test_config_rejects_usb_pins},
    {"gap_zero_current_limit", test_gap_zero_current_limit},
    {"gap_disabled_over_budget", test_gap_disabled_over_budget},
    {"gap_last_limited_after_unchanged", test_gap_last_limited_after_unchanged},
    {"gap_time_near_wrap", test_gap_time_near_wrap},
    {"clock_wrap_keeps_phase", test_clock_wrap_keeps_phase},
    {"gap_config_keys", test_gap_config_keys},
};

// No argument: run every case. With a case name: run only that one (ctest registers each gap case by name).
int main(int argc, char** argv) {
    int rc = 0;
    bool found = argc < 2;
    for (const TestCase& tc : kCases) {
        if (argc >= 2 && std::string(argv[1]) != tc.name) {
            continue;
        }
        found = true;
        const int r = tc.run();
        if (r != 0) {
            std::printf("case %s failed\n", tc.name);
        }
        rc |= r;
    }
    if (!found) {
        std::printf("unknown case %s\n", argv[1]);
        return 2;
    }
    if (rc == 0) {
        std::printf("led tests passed\n");
    }
    return rc;
}
