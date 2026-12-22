// =============================================================================
// SYNWAVE - core/led_effects.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "led_config.hpp"

namespace synwave::hmi {

struct Rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    constexpr bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
    constexpr bool operator!=(const Rgb& o) const { return !(*this == o); }
};

// SYNWAVE colours: white, silver, red and black (black = LED off).
constexpr Rgb kWhite{255, 255, 255};
constexpr Rgb kSilver{192, 192, 192};
constexpr Rgb kRed{255, 0, 0};
constexpr Rgb kBlack{0, 0, 0};

// State of the equipment as the front panel shows it.
enum class EquipmentState { Unknown, Standby, Transmitting, RfMuted, Alarm };

enum class Pattern { Solid, Blink, Breathe, Chase };

struct EffectSpec {
    Rgb color;
    Pattern pattern;
    std::uint32_t period_ms;
};

// State -> colour and pattern. Unknown (no value or a stale one) is never drawn as a healthy state.
constexpr EffectSpec effect_for(EquipmentState state) {
    switch (state) {
        case EquipmentState::Transmitting: return {kWhite, Pattern::Solid, 1000};
        case EquipmentState::RfMuted: return {kSilver, Pattern::Breathe, 3000};
        case EquipmentState::Alarm: return {kRed, Pattern::Blink, 500};
        case EquipmentState::Standby: return {kSilver, Pattern::Solid, 1000};
        case EquipmentState::Unknown: return {kSilver, Pattern::Chase, 2000};
    }
    return {kBlack, Pattern::Solid, 1000};
}

// WS2812B-2020 figures: about 20 mA per colour channel at full level, about 1 mA when idle.
constexpr std::uint32_t kChannelFullMa = 20;
constexpr std::uint32_t kIdleMa = 1;

// Estimated current of a frame in mA, rounded up.
inline std::uint32_t estimate_current_ma(const std::vector<Rgb>& frame) {
    std::uint64_t sum = 0;
    for (const Rgb& p : frame) {
        sum += static_cast<std::uint64_t>(p.r) + p.g + p.b;
    }
    const std::uint64_t active = (sum * kChannelFullMa + 254) / 255;
    return static_cast<std::uint32_t>(active + static_cast<std::uint64_t>(frame.size()) * kIdleMa);
}

namespace detail {

// Intensity 0..255 of a pattern at time t (64-bit, so the phase does not jump when a 32-bit clock wraps).
constexpr std::uint32_t intensity(Pattern pattern, std::uint32_t period_ms, std::uint64_t t_ms) {
    const std::uint32_t period = period_ms == 0 ? 1 : period_ms;
    const std::uint32_t phase = static_cast<std::uint32_t>(t_ms % period);
    switch (pattern) {
        case Pattern::Solid: return 255;
        case Pattern::Blink: return phase < period / 2 ? 255 : 0;
        case Pattern::Breathe: {
            // Triangle wave: up in the first half, down in the second.
            const std::uint32_t half = period / 2 == 0 ? 1 : period / 2;
            const std::uint32_t x = phase < half ? phase : (period - phase < half ? period - phase : half);
            return x * 255 / half;
        }
        case Pattern::Chase: return 255;  // per-LED, see render_frame
    }
    return 0;
}

constexpr std::uint8_t scale(std::uint8_t c, std::uint32_t s256) {
    return static_cast<std::uint8_t>((static_cast<std::uint32_t>(c) * s256) >> 8);
}

constexpr Rgb scale(Rgb c, std::uint32_t s256) { return {scale(c.r, s256), scale(c.g, s256), scale(c.b, s256)}; }

}  // namespace detail

struct RenderResult {
    std::vector<Rgb> frame;
    std::uint32_t current_ma = 0;  // estimate of the frame that is sent (after both limits)
    bool limited = false;          // the current limit lowered the frame
    bool over_budget = false;      // even with every LED off the idle current is above the limit
};

// Frame for the strips. Order of the limits: global brightness first, then the current limit (which always wins).
inline RenderResult render_frame(EquipmentState state, std::uint64_t t_ms, const LedConfig& cfg) {
    RenderResult out;
    const std::size_t n = cfg.led_count < kLedCountMax ? cfg.led_count : kLedCountMax;
    out.frame.assign(n, kBlack);
    if (!cfg.enabled || n == 0) {
        out.current_ma = estimate_current_ma(out.frame);
        out.over_budget = out.current_ma > cfg.max_current_ma;
        return out;
    }
    const EffectSpec spec = effect_for(state);
    const std::uint32_t level = detail::intensity(spec.pattern, spec.period_ms, t_ms);
    // 1..256 fixed-point factor of the global brightness (255 -> 256 means "full").
    const std::uint32_t brightness256 = cfg.brightness == 255 ? 256 : cfg.brightness;
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t lvl = level;
        if (spec.pattern == Pattern::Chase) {
            // A short bright run moving along the strip; the rest stays dark.
            const std::uint64_t step = spec.period_ms / 8 == 0 ? 1 : spec.period_ms / 8;
            const std::size_t head = static_cast<std::size_t>((t_ms / step) % n);
            const std::size_t dist = (i + n - head) % n;
            lvl = dist == 0 ? 255 : (dist == 1 ? 96 : 0);
        }
        const std::uint32_t total = (lvl * brightness256) >> 8;  // 0..255
        out.frame[i] = detail::scale(spec.color, total == 255 ? 256 : total);
    }
    out.current_ma = estimate_current_ma(out.frame);
    if (out.current_ma > cfg.max_current_ma) {
        out.limited = true;
        // Lower the factor of the whole frame until the estimate fits; at most 255 steps, 0 turns everything off.
        const std::vector<Rgb> base = out.frame;
        for (std::uint32_t s = 255; ; --s) {
            for (std::size_t i = 0; i < n; ++i) {
                out.frame[i] = detail::scale(base[i], s);
            }
            out.current_ma = estimate_current_ma(out.frame);
            if (out.current_ma <= cfg.max_current_ma || s == 0) {
                break;
            }
        }
    }
    out.over_budget = out.current_ma > cfg.max_current_ma;
    return out;
}

}  // namespace synwave::hmi
