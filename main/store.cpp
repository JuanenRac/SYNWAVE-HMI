// =============================================================================
// SYNWAVE - main/store.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "store.hpp"

#include <cstdint>
#include <string>

#include "nvs.h"
#include "nvs_flash.h"
#include "screen_text.hpp"
#include "themes.hpp"

namespace synwave::hmi::store {

namespace {

constexpr const char* kSpace = "synwave";

std::string read_text(nvs_handle_t handle, const char* key, std::size_t limit) {
    std::size_t size = 0;
    if (nvs_get_str(handle, key, nullptr, &size) != ESP_OK || size == 0 || size > limit + 1) {
        return {};
    }
    std::string value(size, '\0');
    if (nvs_get_str(handle, key, value.data(), &size) != ESP_OK) {
        return {};
    }
    value.resize(size - 1);
    return value;
}

int read_number(nvs_handle_t handle, const char* key, int fallback, int limit) {
    std::int32_t value = 0;
    return nvs_get_i32(handle, key, &value) == ESP_OK && value >= 0 && value <= limit ? static_cast<int>(value) : fallback;
}

}  // namespace

Settings load() {
    esp_err_t ready = nvs_flash_init();
    if (ready == ESP_ERR_NVS_NO_FREE_PAGES || ready == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        ready = nvs_flash_init();
    }
    Settings s;
    nvs_handle_t handle = 0;
    if (ready != ESP_OK || nvs_open(kSpace, NVS_READONLY, &handle) != ESP_OK) {
        return s;
    }
    s.language = read_number(handle, "lang", s.language, static_cast<int>(kLanguages.size()) - 1);
    s.theme = read_number(handle, "theme", s.theme, static_cast<int>(kThemes.size()) - 1);
    s.brightness = clamp_brightness(read_number(handle, "bright", s.brightness, kMaxBrightness));
    s.wifi_ssid = read_text(handle, "ssid", kMaxSsid);
    s.wifi_password = read_text(handle, "wpass", kMaxWifiPassword);
    s.server_url = read_text(handle, "url", kMaxServerUrl);
    s.token = read_text(handle, "token", kMaxToken);
    s.allow_plain_http = read_number(handle, "http", 0, 1) == 1;
    s.cert_sha256 = read_text(handle, "pin", pin::kHexLength);
    if (!pin::is_valid(s.cert_sha256)) {
        s.cert_sha256.clear();
    }
    s.source = read_number(handle, "source", 0, 1) == 1 ? Source::Network : Source::Usb;
    s.update_github = read_number(handle, "upgh", 0, 1) == 1;
    s.update_package = read_number(handle, "uppkg", 0, 1) == 1;
    s.setup_step = read_number(handle, "setup", 0, kSetupSteps - 1);
    s.setup_offered = read_number(handle, "offered", 0, 1) != 0;
    s.edit_equipment = read_number(handle, "edcfg", 1, 1) != 0;
    s.edit_rds = read_number(handle, "edrds", 1, 1) != 0;
    s.edit_level = read_number(handle, "edlvl", 1, 1) != 0;
    s.edit_timetable = read_number(handle, "edtt", 1, 1) != 0;
    s.edit_multiplex = read_number(handle, "edmux", 1, 1) != 0;
    s.edit_network = read_number(handle, "ednet", 1, 1) != 0;
    s.edit_analyzer = read_number(handle, "edan", 1, 1) != 0;
    s.analyzer_screens = read_number(handle, "rfan", 1, 1) != 0;
    s.live_meters = read_number(handle, "lvlm", 1, 1) != 0;
    s.ews_screen = read_number(handle, "ews", 0, 1) != 0;
    s.menu_all = read_number(handle, "allpages", 0, 1) != 0;
    s.card_enabled = read_number(handle, "card", 0, 1) != 0;
    s.card_passwords = read_number(handle, "cardpw", 0, 1) != 0;
    nvs_close(handle);
    return s;
}

bool save(const Settings& s) {
    nvs_handle_t handle = 0;
    if (nvs_open(kSpace, NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    bool ok = nvs_set_i32(handle, "lang", s.language) == ESP_OK;
    ok = nvs_set_i32(handle, "theme", s.theme) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "bright", s.brightness) == ESP_OK && ok;
    ok = nvs_set_str(handle, "ssid", s.wifi_ssid.c_str()) == ESP_OK && ok;
    ok = nvs_set_str(handle, "wpass", s.wifi_password.c_str()) == ESP_OK && ok;
    ok = nvs_set_str(handle, "url", s.server_url.c_str()) == ESP_OK && ok;
    ok = nvs_set_str(handle, "token", s.token.c_str()) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "http", s.allow_plain_http) == ESP_OK && ok;
    ok = nvs_set_str(handle, "pin", s.cert_sha256.c_str()) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "source", static_cast<int>(s.source)) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "upgh", s.update_github) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "uppkg", s.update_package) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "setup", s.setup_step) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "offered", s.setup_offered ? 1 : 0) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "edcfg", s.edit_equipment) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "edrds", s.edit_rds) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "edlvl", s.edit_level) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "edtt", s.edit_timetable) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "edmux", s.edit_multiplex) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "ednet", s.edit_network) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "edan", s.edit_analyzer) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "rfan", s.analyzer_screens) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "lvlm", s.live_meters) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "ews", s.ews_screen) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "allpages", s.menu_all) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "card", s.card_enabled) == ESP_OK && ok;
    ok = nvs_set_i32(handle, "cardpw", s.card_passwords) == ESP_OK && ok;
    ok = nvs_commit(handle) == ESP_OK && ok;
    nvs_close(handle);
    return ok;
}

CodeRecord load_code() {
    CodeRecord record;
    nvs_handle_t handle = 0;
    if (nvs_open(kSpace, NVS_READONLY, &handle) != ESP_OK) {
        return record;
    }
    std::size_t salt = record.salt.size();
    std::size_t hash = record.hash.size();
    record.set = nvs_get_blob(handle, "csalt", record.salt.data(), &salt) == ESP_OK && salt == record.salt.size() &&
                 nvs_get_blob(handle, "chash", record.hash.data(), &hash) == ESP_OK && hash == record.hash.size();
    record.failures = read_number(handle, "cfail", 0, 1000);
    nvs_close(handle);
    return record;
}

bool save_code(const CodeRecord& record) {
    nvs_handle_t handle = 0;
    if (nvs_open(kSpace, NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    bool ok = nvs_set_i32(handle, "cfail", record.failures) == ESP_OK;
    if (record.set) {
        ok = nvs_set_blob(handle, "csalt", record.salt.data(), record.salt.size()) == ESP_OK && ok;
        ok = nvs_set_blob(handle, "chash", record.hash.data(), record.hash.size()) == ESP_OK && ok;
    }
    ok = nvs_commit(handle) == ESP_OK && ok;
    nvs_close(handle);
    return ok;
}

}  // namespace synwave::hmi::store
