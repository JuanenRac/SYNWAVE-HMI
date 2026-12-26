// =============================================================================
// SYNWAVE - main/sd_card.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The microSD card of the display: SDMMC slot 0 (CLK 43, CMD 44, D0-D3 39-42), its pins powered by the internal LDO
// channel 4. The ESP32-C6 (Wi-Fi) is on slot 1 of the same controller, so the card is mounted only while a person saves
// or loads the settings and released right after; every command of the card takes the lock the link also takes
// (sdmmc_share.c). Nothing on the card is run and a card is never formatted. NOT VERIFIED ON A BOARD.
#pragma once

#include <functional>
#include <string>

namespace synwave::hmi::sdcard {

enum class Open { Ok, NoCard, Format, Unreadable };

// Mounts the card, runs `use` with the folder it is mounted on and releases it. It blocks for seconds: never call it
// from the task that draws. One call at a time.
Open with_card(const std::function<void(const std::string& root)>& use);

}  // namespace synwave::hmi::sdcard
