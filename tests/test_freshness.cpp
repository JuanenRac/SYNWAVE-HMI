// =============================================================================
// SYNWAVE - tests/test_freshness.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "freshness.hpp"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (false)

int main() {
    using synwave::hmi::Shown;
    using synwave::hmi::shown;
    CHECK(shown(false, 0, 100) == Shown::Unknown);
    CHECK(shown(true, 100, 100) == Shown::Valid);
    CHECK(shown(true, 101, 100) == Shown::Stale);
    return 0;
}
