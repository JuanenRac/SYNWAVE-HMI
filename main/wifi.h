// =============================================================================
// SYNWAVE - main/wifi.h
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Wi-Fi as a station through the ESP32-C6 of the display (esp_hosted over SDIO). The cable network keeps the default
// route while it has an address. The ESP32-C6 carries the firmware of the same esp_hosted version.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  char ssid[33];
  int8_t rssi;     // dBm: the nearer to 0, the stronger
  uint8_t secure;  // 0: open
} wifi_network_t;

// What the radio last said about the chosen network.
typedef enum { WAVE_WIFI_JOINING = 0, WAVE_WIFI_JOINED, WAVE_WIFI_NOT_FOUND, WAVE_WIFI_REFUSED } wave_wifi_state_t;
wave_wifi_state_t wave_wifi_state(void);
// Starts the radio and joins the network (leaving the one it was on); it keeps trying after a cut.
esp_err_t wave_wifi_join(const char* ssid, const char* password);
// Stops trying and leaves the network.
void wave_wifi_leave(void);
// The address, or "" while there is none.
void wave_wifi_address(char* out, size_t size);
// Searches the networks around and blocks for a few seconds. Up to `max` networks in `out`, one per name, the
// strongest first. Returns how many, or a negative esp_err_t.
int wave_wifi_scan(wifi_network_t* out, int max);

#ifdef __cplusplus
}
#endif
