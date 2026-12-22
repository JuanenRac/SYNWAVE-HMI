// =============================================================================
// SYNWAVE - main/app_main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "esp_app_desc.h"
#include "esp_log.h"
#include "freshness.hpp"
#include "sdkconfig.h"

// The panel of the equipment carries an ESP32-P4 of revision 3.x; an image built for older revisions does not run on it.
#if defined(CONFIG_ESP32P4_SELECTS_REV_LESS_V3) || CONFIG_ESP32P4_REV_MIN_FULL < 300
#error "SYNWAVE-HMI must be built for ESP32-P4 revision 3.0 or later (delete sdkconfig and rebuild from sdkconfig.defaults)"
#endif

static const char* const TAG = "synwave_hmi";

// The skeleton only starts and logs: there is no screen driver and no link to the compute module yet.
extern "C" void app_main(void) {
    const bool unknown = synwave::hmi::shown(false, 0, 0) == synwave::hmi::Shown::Unknown;
    ESP_LOGI(TAG, "SYNWAVE-HMI %s started, no data source (%s)", esp_app_get_description()->version, unknown ? "unknown" : "error");
}
