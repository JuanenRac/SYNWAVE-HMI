// =============================================================================
// SYNWAVE - main/net.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The server over the network: a task of its own reads the state every second and sends the request to mute at once.
// It runs only while the data source is the network and the settings allow it (core/settings.hpp).
#pragma once

#include <cstdint>

#include "led_effects.hpp"
#include "server_client.hpp"
#include "settings.hpp"

namespace synwave::hmi::net {

struct Snapshot {
    bool linked = false;
    EquipmentState state = EquipmentState::Unknown;
    NetMute mute = NetMute::None;
    bool may_mute = false;
};

void start(const Settings& settings);
void configure(const Settings& settings);
void mute();
Snapshot snapshot(std::uint64_t now_ms);

}  // namespace synwave::hmi::net
