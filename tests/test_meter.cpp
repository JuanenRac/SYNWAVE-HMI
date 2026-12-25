// =============================================================================
// SYNWAVE - tests/test_meter.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "meter.hpp"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (false)

int main() {
    using namespace synwave::hmi::meter;
    Ballistics m;
    CHECK(!m.present && m.peak == kFloor);
    // the bar is almost there in 100 ms; the average follows more slowly; the peak is held
    for (int i = 0; i < 3; ++i) {
        m.step(-10.0f, -18.0f, 33);
    }
    CHECK(m.present && m.peak > -12.0f && m.peak <= -10.0f && m.average < m.peak);
    CHECK(m.hold == m.peak);
    for (int i = 0; i < 60; ++i) {
        m.step(-10.0f, -18.0f, 33);
    }
    CHECK(m.average > -18.5f && m.average < -17.5f);
    // it falls at 20 dB a second and never below the reading; the hold waits first
    const float top = m.hold;
    for (int i = 0; i < 10; ++i) {
        m.step(-40.0f, -45.0f, 100);
    }
    CHECK(m.peak < -29.5f && m.peak > -30.5f);
    CHECK(m.hold == top);
    for (int i = 0; i < 40; ++i) {
        m.step(-40.0f, -45.0f, 100);
    }
    CHECK(m.peak == -40.0f && m.hold == -40.0f);
    // no reading: empty at once, never the last level as if it were live
    m.step(std::nullopt, std::nullopt, 33);
    CHECK(!m.present && m.peak == kFloor && m.hold == kFloor);
    // without an average the peak stands for it; beyond the scale is held inside it
    m.step(6.0f, std::nullopt, 1000);
    CHECK(m.present && m.peak <= 0.0f && m.peak > -0.1f);
    CHECK(segments_of(kFloor) == 0 && segments_of(0.0f) == kSegments && segments_of(-200.0f) == 0);
    CHECK(segments_of(-30.0f) == kSegments / 2);
    CHECK(segment_start(0) == kFloor && segment_start(kSegments) == 0.0f);
    return 0;
}
