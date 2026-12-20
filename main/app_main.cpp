// =============================================================================
// SYNWAVE - main/app_main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "esp_app_desc.h"
#include "esp_log.h"
#include "freshness.hpp"

static const char* const TAG = "synwave_hmi";

// The skeleton only starts and logs: there is no screen driver and no link to the compute module yet.
extern "C" void app_main(void) {
    const bool unknown = synwave::hmi::shown(false, 0, 0) == synwave::hmi::Shown::Unknown;
    ESP_LOGI(TAG, "SYNWAVE-HMI %s started, no data source (%s)", esp_app_get_description()->version, unknown ? "unknown" : "error");
}
