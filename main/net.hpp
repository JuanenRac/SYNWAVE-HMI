// =============================================================================
// SYNWAVE - main/net.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The server over the network: a task of its own reads it every second and sends the request to mute at once.
// It runs while a server is set up and the settings allow it (core/settings.hpp), for the pages of the screen; its
// state and its mute are used only while the data source is the network.
#pragma once

#include <cstdint>

#include "detail.hpp"
#include "led_effects.hpp"
#include "server_client.hpp"
#include "settings.hpp"

namespace synwave::hmi::net {

struct Snapshot {
    bool linked = false;
    EquipmentState state = EquipmentState::Unknown;
    NetMute mute = NetMute::None;
    bool may_mute = false;
    bool audit_only = false;  // the token reads the audit and nothing else
    Details detail;  // not valid without an answer of the last 3 s
};

void start(const Settings& settings);
void configure(const Settings& settings);
void mute();
Snapshot snapshot(std::uint64_t now_ms);

}  // namespace synwave::hmi::net
