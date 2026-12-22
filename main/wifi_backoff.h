// =============================================================================
// SYNWAVE - main/wifi_backoff.h
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The wait before joining again after a cut: at once at first, then 1, 2, 4, 8 and at most 15 seconds.
#pragma once
#include <stdint.h>

// `failures`: cuts in a row since the radio last held an address.
static inline uint32_t wifi_retry_delay_ms(uint32_t failures) {
  if (failures <= 1) return 250;
  uint32_t shift = failures - 2;
  if (shift > 4) shift = 4;
  const uint32_t delay = 1000u << shift;
  return delay > 15000u ? 15000u : delay;
}
