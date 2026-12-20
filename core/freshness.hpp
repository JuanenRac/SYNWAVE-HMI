// =============================================================================
// SYNWAVE - core/freshness.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#pragma once

#include <cstdint>

namespace synwave::hmi {

enum class Shown { Unknown, Stale, Valid };

// How a value is drawn: without a value it is unknown, an old value is stale; neither is ever drawn as zero or as good.
constexpr Shown shown(bool has_value, std::uint32_t age_ms, std::uint32_t limit_ms) {
    if (!has_value) {
        return Shown::Unknown;
    }
    return age_ms > limit_ms ? Shown::Stale : Shown::Valid;
}

}  // namespace synwave::hmi
