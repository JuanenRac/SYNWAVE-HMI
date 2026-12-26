/* =============================================================================
 * SYNWAVE - main/audio_out.h
 * Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
 * GPL-3.0-or-later - see LICENSE
 * ===========================================================================*/
/* The loudspeaker of the display: codec ES8311 on I2S and I2C, amplifier switched by one pin. The volume is held below
 * the most the codec gives so that the small loudspeaker is not strained. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Makes the codec ready and leaves the amplifier off. */
esp_err_t audio_out_start(i2c_master_bus_handle_t bus);
/* 16 bit, one channel at 16 kHz; opens the codec and the amplifier when they were closed. volume: 0 to 100. */
esp_err_t audio_out_write(const void* sound, size_t bytes, int volume);
/* Silence and the amplifier off. */
void audio_out_close(void);

#ifdef __cplusplus
}
#endif
