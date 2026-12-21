// =============================================================================
// SYNWAVE - core/led_driver.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "led_effects.hpp"

namespace synwave::hmi {

// What the controller needs from a strip. The hardware driver (ESP32-P4, level shifter 3.3 -> 5 V) implements it;
// the host tests use LedSimulator. Nothing here has run on real hardware.
class LedDriver {
public:
    virtual ~LedDriver() = default;
    virtual bool show(const std::vector<Rgb>& frame) = 0;
};

// WS2812B wire order is green, red, blue.
inline std::vector<std::uint8_t> encode_grb(const std::vector<Rgb>& frame) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(frame.size() * 3);
    for (const Rgb& p : frame) {
        bytes.push_back(p.g);
        bytes.push_back(p.r);
        bytes.push_back(p.b);
    }
    return bytes;
}

// Host simulator: keeps what was sent, counts the calls and can fail on demand.
class LedSimulator final : public LedDriver {
public:
    bool show(const std::vector<Rgb>& frame) override {
        ++calls_;
        if (fail_) {
            return false;
        }
        last_ = frame;
        ++shown_;
        return true;
    }
    void set_fail(bool fail) { fail_ = fail; }
    const std::vector<Rgb>& last() const { return last_; }
    std::uint32_t calls() const { return calls_; }
    std::uint32_t shown() const { return shown_; }

private:
    std::vector<Rgb> last_;
    std::uint32_t calls_ = 0;
    std::uint32_t shown_ = 0;
    bool fail_ = false;
};

enum class LedStatus { Ok, Unchanged, DriverFailed };

// Renders the state and sends the frame only when it changed. A failed send is retried on the next call.
class LedController {
public:
    LedController(LedDriver& driver, const LedConfig& config) : driver_(driver), config_(config) {}

    LedStatus update(EquipmentState state, std::uint32_t now_ms) {
        RenderResult r = render_frame(state, now_ms, config_);
        last_current_ma_ = r.current_ma;
        last_limited_ = r.limited;
        if (have_sent_ && r.frame == sent_) {
            return LedStatus::Unchanged;
        }
        if (!driver_.show(r.frame)) {
            have_sent_ = false;
            return LedStatus::DriverFailed;
        }
        sent_ = r.frame;
        have_sent_ = true;
        return LedStatus::Ok;
    }

    std::uint32_t last_current_ma() const { return last_current_ma_; }
    bool last_limited() const { return last_limited_; }

private:
    LedDriver& driver_;
    LedConfig config_;
    std::vector<Rgb> sent_;
    bool have_sent_ = false;
    std::uint32_t last_current_ma_ = 0;
    bool last_limited_ = false;
};

}  // namespace synwave::hmi
