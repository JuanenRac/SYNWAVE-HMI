// =============================================================================
// SYNWAVE - main/app_main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "driver/usb_serial_jtag.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "panel_app.hpp"
#include "sdkconfig.h"

// The panel of the equipment carries an ESP32-P4 of revision 3.x; an image built for older revisions does not run on it.
#if defined(CONFIG_ESP32P4_SELECTS_REV_LESS_V3) || CONFIG_ESP32P4_REV_MIN_FULL < 300
#error "SYNWAVE-HMI must be built for ESP32-P4 revision 3.0 or later (delete sdkconfig and rebuild from sdkconfig.defaults)"
#endif

namespace {

const char* const TAG = "synwave_hmi";

constexpr std::uint32_t kReadWaitMs = 20;

// The native USB port (USB Serial/JTAG), the link with the compute module. The console stays on UART0.
class UsbPort final : public synwave::hmi::SerialPort {
public:
    bool open() {
        usb_serial_jtag_driver_config_t config = {};
        config.rx_buffer_size = 8192;  // more than the largest frame
        config.tx_buffer_size = 1024;
        return usb_serial_jtag_driver_install(&config) == ESP_OK;
    }
    std::size_t read(char* data, std::size_t size, std::uint32_t wait_ms) override {
        const int got = usb_serial_jtag_read_bytes(data, static_cast<std::uint32_t>(size), pdMS_TO_TICKS(wait_ms));
        return got > 0 ? static_cast<std::size_t>(got) : 0;
    }
    bool write(std::string_view data) override {
        return usb_serial_jtag_write_bytes(data.data(), data.size(), 0) == static_cast<int>(data.size());
    }
};

std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); }

}  // namespace

// There is no screen or LED strip driver yet: what there is to show goes to the console when it changes.
extern "C" void app_main(void) {
    static UsbPort port;
    static synwave::hmi::PanelApp app(port);
    if (!port.open()) {
        ESP_LOGE(TAG, "cannot open the USB port: no data source (unknown)");
        return;
    }
    ESP_LOGI(TAG, "SYNWAVE-HMI %s started, waiting for the compute module (unknown)", esp_app_get_description()->version);
    synwave::hmi::PanelView shown;
    for (;;) {
        const synwave::hmi::PanelView view = app.step(now_ms, kReadWaitMs);
        if (view != shown) {
            shown = view;
            ESP_LOGI(TAG, "link %s, state %s, mute %s", view.linked ? "up" : "down", synwave::hmi::name_of(view.state),
                     synwave::hmi::name_of(view.mute));
        }
    }
}
