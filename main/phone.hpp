// =============================================================================
// SYNWAVE - main/phone.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The Wi-Fi end of the paired phones: listens only while switched on here and offered by the computer, and carries the
// bytes to the relay (core/phone_link.hpp). The switch is off as shipped and kept in NVS.
#pragma once

#include "phone_link.hpp"

namespace synwave::hmi::phone {

void start(PhoneRelay& relay);
bool enabled();
void set_enabled(bool on);

}  // namespace synwave::hmi::phone
