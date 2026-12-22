// =============================================================================
// SYNWAVE - main/store.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The settings in the NVS partition of the flash. It is not encrypted: whoever holds the board can read the Wi-Fi
// password and the token, so give the screen a user that may only read and ask for a mute.
#pragma once

#include "settings.hpp"

namespace synwave::hmi::store {

// Starts the NVS partition and reads what is saved; anything missing or out of range keeps its default.
Settings load();
bool save(const Settings& settings);

}  // namespace synwave::hmi::store
