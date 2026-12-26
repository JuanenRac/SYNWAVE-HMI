// =============================================================================
// SYNWAVE - tests/test_build_settings.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Checks the files the firmware build reads (no ESP-IDF needed): the chip revision, the partition table and the
// rules that keep the native USB port alive.
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    CHECK(in.good());
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

static std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        out.push_back(line);
    }
    return out;
}

static bool has_line(const std::vector<std::string>& all, const std::string& wanted) {
    for (const std::string& line : all) {
        if (line == wanted) {
            return true;
        }
    }
    return false;
}

static void check_sdkconfig(const fs::path& root) {
    const auto all = lines(read(root / "sdkconfig.defaults"));
    CHECK(has_line(all, "CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n"));
    CHECK(has_line(all, "CONFIG_ESP32P4_REV_MIN_300=y"));
    CHECK(has_line(all, "CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y"));
    CHECK(has_line(all, "CONFIG_PARTITION_TABLE_OFFSET=0x10000"));
    CHECK(has_line(all, "CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y"));
    CHECK(has_line(all, "CONFIG_ESP_CONSOLE_SECONDARY_NONE=y"));
    CHECK(has_line(all, "CONFIG_ESP_MAIN_TASK_STACK_SIZE=24576"));
    // Secure boot and flash encryption burn fuses for good: never enabled during development.
    for (const std::string& line : all) {
        CHECK(line != "CONFIG_SECURE_BOOT=y");
        CHECK(line != "CONFIG_SECURE_FLASH_ENC_ENABLED=y");
    }
}

static void check_partitions(const fs::path& root) {
    constexpr std::uint64_t kFlashBytes = 16ull * 1024 * 1024;
    constexpr std::uint64_t kTableEnd = 0x11000;
    std::uint64_t end = kTableEnd;
    std::vector<std::uint64_t> app_sizes;
    for (const std::string& line : lines(read(root / "main" / "partitions.csv"))) {
        if (line.empty() || line.front() == '#') {
            continue;
        }
        std::vector<std::string> fields;
        std::istringstream in(line);
        for (std::string field; std::getline(in, field, ',');) {
            field.erase(0, field.find_first_not_of(' '));
            fields.push_back(field);
        }
        CHECK(fields.size() == 5);
        if (fields.size() != 5) {
            continue;
        }
        const std::uint64_t offset = std::stoull(fields[3], nullptr, 0);
        const std::uint64_t size = std::stoull(fields[4], nullptr, 0);
        CHECK(offset >= end);  // in order and without overlap
        end = offset + size;
        if (fields[1] == "app") {
            CHECK(offset % 0x10000 == 0);
            app_sizes.push_back(size);
        }
    }
    CHECK(end <= kFlashBytes);
    CHECK(app_sizes.size() == 2);
    CHECK(app_sizes.size() == 2 && app_sizes[0] == app_sizes[1]);
}

// The native port is the only way to the display: sleeping or taking over its pins would make it disappear.
static void check_usb_port_kept(const fs::path& root) {
    const char* const forbidden[] = {"esp_deep_sleep", "esp_light_sleep", "usb_serial_jtag_ll_phy_enable_pad",
                                     "GPIO_NUM_24", "GPIO_NUM_25"};
    int scanned = 0;
    for (const char* folder : {"main", "core"}) {
        for (const auto& entry : fs::recursive_directory_iterator(root / folder)) {
            const fs::path ext = entry.path().extension();
            if (ext != ".cpp" && ext != ".hpp" && ext != ".c" && ext != ".h") {
                continue;
            }
            const std::string text = read(entry.path());
            ++scanned;
            for (const char* word : forbidden) {
                CHECK(text.find(word) == std::string::npos);
            }
        }
    }
    CHECK(scanned > 0);
}

// A secret field is never made without the button that shows what is typed.
static void check_secret_fields_have_an_eye(const fs::path& root) {
    int secrets = 0;
    for (const auto& entry : fs::directory_iterator(root / "main")) {
        if (entry.path().extension() != ".cpp") {
            continue;
        }
        const auto all = lines(read(entry.path()));
        for (std::size_t i = 0; i < all.size(); ++i) {
            const std::size_t at = all[i].find("lv_textarea_set_password_mode(");
            // the eye itself turns the mode on and off
            if (at == std::string::npos || all[i].find("!hidden") != std::string::npos) {
                continue;
            }
            ++secrets;
            bool found = false;
            for (std::size_t j = i; j < all.size() && j < i + 14; ++j) {
                found = found || all[j].find("eye(") != std::string::npos;
            }
            CHECK(found);
        }
    }
    CHECK(secrets >= 2);
}

int main() {
    const fs::path root = SYNWAVE_REPO_ROOT;
    check_sdkconfig(root);
    check_partitions(root);
    check_usb_port_kept(root);
    check_secret_fields_have_an_eye(root);
    if (failures != 0) {
        return 1;
    }
    std::puts("build settings ok");
    return 0;
}
