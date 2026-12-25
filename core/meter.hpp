// =============================================================================
// SYNWAVE - core/meter.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The movement of a level meter, the same in every SYNWAVE client: a scale of -60 to 0 dBFS, a bar that rises almost
// at once and falls at a steady rate, an average that moves more slowly and a held peak that waits and then falls.
// Readings arrive a few times a second; the meter is stepped many times a second in between. A meter without a reading
// is empty and says so: it never keeps the last level as if it were live.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace synwave::hmi::meter {

constexpr float kFloor = -60.0f;      // dBFS at the left end of the scale
constexpr float kAmber = -18.0f;      // from here the zone is amber
constexpr float kRed = -9.0f;         // and from here red
constexpr float kAttackMs = 30.0f;    // time constant of the rise
constexpr float kFallPerS = 20.0f;    // dB a second of the bar and of the held peak
constexpr float kAverageMs = 200.0f;  // time constant of the average
constexpr std::uint32_t kHoldMs = 1500;
constexpr int kSegments = 48;         // of 1.25 dB each

struct Ballistics {
    float peak = kFloor;
    float average = kFloor;
    float hold = kFloor;
    std::uint32_t held_ms = 0;  // since the held peak was set
    bool present = false;       // there is a reading

    // `dt_ms` after the last step, towards the latest reading.
    void step(const std::optional<float>& to_peak, const std::optional<float>& to_average, std::uint32_t dt_ms) {
        present = to_peak.has_value() || to_average.has_value();
        if (!present) {
            peak = average = hold = kFloor;
            held_ms = 0;
            return;
        }
        const float dt = static_cast<float>(std::min<std::uint32_t>(dt_ms, 1000));
        const float wanted = std::clamp(to_peak ? *to_peak : *to_average, kFloor, 0.0f);
        if (wanted >= peak) {
            peak += (wanted - peak) * (1.0f - std::exp(-dt / kAttackMs));
            if (wanted - peak < 0.05f) {
                peak = wanted;
            }
        } else {
            peak = std::max(wanted, peak - kFallPerS * dt / 1000.0f);
        }
        const float mean = std::clamp(to_average ? *to_average : wanted, kFloor, 0.0f);
        average += (mean - average) * (1.0f - std::exp(-dt / kAverageMs));
        if (peak >= hold) {
            hold = peak;
            held_ms = 0;
        } else {
            held_ms += dt_ms;
            if (held_ms > kHoldMs) {
                hold = std::max(peak, hold - kFallPerS * dt / 1000.0f);
            }
        }
    }
};

// How many segments are lit up to `level`; none at the floor.
inline int segments_of(float level) {
    const float part = (std::clamp(level, kFloor, 0.0f) - kFloor) / -kFloor;
    return static_cast<int>(std::lround(part * kSegments));
}

// The level at the start of a segment, which gives its zone.
constexpr float segment_start(int segment) { return kFloor + static_cast<float>(segment) * (-kFloor / kSegments); }

}  // namespace synwave::hmi::meter
