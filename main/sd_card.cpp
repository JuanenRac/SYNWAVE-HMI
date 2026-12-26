// =============================================================================
// SYNWAVE - main/sd_card.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// See sd_card.hpp. The same way of mounting as the panels of A.R.M.O.R. of the same author on this board. NOT VERIFIED
// ON A BOARD.
#include "sd_card.hpp"

#include "card_file.hpp"
#include "ff.h"

// SDXC cards come formatted exFAT: without it (components/fatfs) they would not be read
static_assert(FF_FS_EXFAT == 1, "FatFs must be built with exFAT");

#include <cstddef>
#include <cstdint>
#include <mutex>

#include "driver/sdmmc_host.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sd_pwr_ctrl_interface.h"
#include "sdmmc_cmd.h"
#include "sdmmc_share.h"

namespace synwave::hmi::sdcard {
namespace {

const char* const TAG = "sdcard";
constexpr const char* kRoot = "/sdcard";
constexpr int kLdoChannel = 4;
constexpr int kIoMillivolts = 3300;

std::mutex g_one;
sd_pwr_ctrl_drv_t g_power_driver{};
sd_pwr_ctrl_handle_t g_power = nullptr;

esp_err_t set_io_voltage(void* context, int millivolts) {
    return esp_ldo_channel_adjust_voltage(static_cast<esp_ldo_channel_handle_t>(context), millivolts);
}

// The LDO channel of the pins is taken once, at 3.3 V, and kept.
bool power_ready() {
    if (g_power != nullptr) {
        return true;
    }
    esp_ldo_channel_config_t ldo{};
    ldo.chan_id = kLdoChannel;
    ldo.voltage_mv = kIoMillivolts;
    ldo.flags.adjustable = 1;
    esp_ldo_channel_handle_t channel = nullptr;
    if (esp_ldo_acquire_channel(&ldo, &channel) != ESP_OK) {
        ESP_LOGE(TAG, "the power of the pins of the card (LDO %d) could not be taken", kLdoChannel);
        return false;
    }
    g_power_driver.set_io_voltage = set_io_voltage;
    g_power_driver.ctx = channel;
    g_power = &g_power_driver;
    return true;
}

// The radio may have started the controller already: that is not a failure of the card.
esp_err_t host_init() {
    const esp_err_t result = sdmmc_host_init();
    return result == ESP_ERR_INVALID_STATE ? ESP_OK : result;
}

esp_err_t mount_with(int width, int khz, sdmmc_card_t** card) {
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();  // its deinit releases only the slot given
    host.slot = SDMMC_HOST_SLOT_0;
    host.max_freq_khz = khz;
    host.init = host_init;
    host.pwr_ctrl_handle = g_power;
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();  // slot 0 uses its fixed pins
    slot.width = static_cast<uint8_t>(width);
    slot.cd = SDMMC_SLOT_NO_CD;
    slot.wp = SDMMC_SLOT_NO_WP;
    esp_vfs_fat_sdmmc_mount_config_t config{};
    config.format_if_mount_failed = false;  // a card is never formatted by itself
    config.max_files = 3;
    config.allocation_unit_size = 16 * 1024;
    synwave_sdmmc_lock();
    const esp_err_t result = esp_vfs_fat_sdmmc_mount(kRoot, &host, &slot, &config, card);
    synwave_sdmmc_unlock();
    return result;
}

}  // namespace

Open with_card(const std::function<void(const std::string& root)>& use) {
    const std::lock_guard<std::mutex> one(g_one);
    if (!power_ready()) {
        return Open::NoCard;
    }
    // a card whose sectors time out at full speed is tried again slower and on one data line: the controller is shared
    const struct {
        int width;
        int khz;
    } ways[] = {{4, SDMMC_FREQ_DEFAULT}, {4, 5000}, {1, 5000}};
    sdmmc_card_t* card = nullptr;
    esp_err_t result = ESP_FAIL;
    for (const auto& way : ways) {
        result = mount_with(way.width, way.khz, &card);
        // ESP_FAIL: the card answers and holds no file system that can be mounted
        if (result == ESP_OK || result == ESP_FAIL) {
            break;
        }
        ESP_LOGI(TAG, "mount with %d data line(s) at %d kHz: %s", way.width, way.khz, esp_err_to_name(result));
    }
    if (result != ESP_OK) {
        switch (card::mount_fault(result)) {
            case card::MountFault::NoCard: return Open::NoCard;
            case card::MountFault::Format: return Open::Format;
            default: return Open::Unreadable;
        }
    }
    use(kRoot);
    synwave_sdmmc_lock();
    esp_vfs_fat_sdcard_unmount(kRoot, card);
    synwave_sdmmc_unlock();
    return Open::Ok;
}

}  // namespace synwave::hmi::sdcard
