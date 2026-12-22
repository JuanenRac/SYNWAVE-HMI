// =============================================================================
// SYNWAVE - core/themes.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The colour themes of the screen. The first one is the main theme: white, silver, red and black, the colours of the
// SYNWAVE banner. The colours that mean a state (ok, warning, danger) stay readable in every theme.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace synwave::hmi {

struct Palette {
    const char* name;  // a brand name, the same in every language
    std::uint32_t background;
    std::uint32_t surface;
    std::uint32_t border;
    std::uint32_t text;
    std::uint32_t muted;   // secondary text
    std::uint32_t accent;  // buttons, selected page, brand line
    std::uint32_t on_accent;
    std::uint32_t ok;
    std::uint32_t warning;
    std::uint32_t danger;
};

inline constexpr std::array<Palette, 5> kThemes{{
    {"SYNWAVE", 0x0B0B0D, 0x16171A, 0x5E656E, 0xFFFFFF, 0xB2BAC2, 0xD90429, 0xFFFFFF, 0x3DDC84, 0xFFB300, 0xFF2A3C},
    {"Silver", 0xEBEFF3, 0xFFFFFF, 0x8F98A3, 0x0B0B0D, 0x4A5058, 0xB00320, 0xFFFFFF, 0x1B7F45, 0x9A6200, 0xC4001A},
    {"Crimson", 0x1A0206, 0x2C050C, 0x8B0000, 0xFFF4F4, 0xD8B4B8, 0xE60017, 0xFFFFFF, 0x55D98D, 0xFFC247, 0xFF5464},
    {"Graphite", 0x1C1F24, 0x272B32, 0x646B73, 0xF5F7F9, 0xA9B1BA, 0x9BA1A8, 0x0B0B0D, 0x4FD18B, 0xF2B134, 0xFF4D5E},
    {"Night", 0x000000, 0x0E0405, 0x3A1014, 0xE07078, 0x8C454B, 0x7A0014, 0xF0C0C4, 0x5A9A6A, 0xA0782A, 0xD02030},
}};

// An index that is not a theme gives the main theme.
constexpr const Palette& theme(int index) {
    return kThemes[index >= 0 && static_cast<std::size_t>(index) < kThemes.size() ? static_cast<std::size_t>(index) : 0];
}

}  // namespace synwave::hmi
