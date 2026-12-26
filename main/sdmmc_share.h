// =============================================================================
// SYNWAVE - main/sdmmc_share.h
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// One lock over the SDMMC controller that the microSD card (slot 0) and the link to the ESP32-C6 (slot 1) share. Without
// it the card can take the controller in the middle of a transfer of the link, which then fails and restarts the radio.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void synwave_sdmmc_lock(void);    // recursive
void synwave_sdmmc_unlock(void);

#ifdef __cplusplus
}
#endif
