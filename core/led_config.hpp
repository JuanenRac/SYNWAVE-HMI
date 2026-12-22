// =============================================================================
// SYNWAVE - core/led_config.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace synwave::hmi {

// Settings of the front-panel LED strips. They are read from the configuration file (key=value lines), never fixed in code.
struct LedConfig {
    bool enabled = true;                   // enabled=0 keeps every LED off
    std::uint16_t led_count = 56;          // LEDs on both strips together
    std::uint8_t brightness = 64;          // global brightness, 0..255 (conservative default)
    std::uint16_t max_current_ma = 500;    // hard limit of the estimated strip current
    std::uint8_t data_gpio = 4;            // data pin (level shifter 3.3 V -> 5 V in front of the strips)
};

// Hard limits that the configuration file cannot exceed.
constexpr std::uint16_t kLedCountMax = 256;
constexpr std::uint16_t kLedCurrentCeilingMa = 1000;
constexpr std::uint8_t kLedGpioMax = 54;
// GPIO24 and GPIO25 are the native USB port of the display, its only link with the compute module.
constexpr std::uint8_t kUsbGpioFirst = 24;
constexpr std::uint8_t kUsbGpioLast = 25;

struct LedConfigResult {
    LedConfig config;
    std::uint32_t applied = 0;   // lines applied
    std::uint32_t rejected = 0;  // unknown keys, bad values or values out of range (the default is kept)
    const char* first_error = nullptr;  // short reason for the first rejected line; nullptr when none was rejected
};

namespace detail {

constexpr std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
        s.remove_suffix(1);
    }
    return s;
}

// Decimal unsigned number; false when empty, with other characters or above `max`.
constexpr bool parse_uint(std::string_view s, std::uint32_t max, std::uint32_t& out) {
    if (s.empty() || s.size() > 6) {
        return false;
    }
    std::uint32_t value = 0;
    for (char c : s) {
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + static_cast<std::uint32_t>(c - '0');
    }
    if (value > max) {
        return false;
    }
    out = value;
    return true;
}

}  // namespace detail

// Parses the text of the configuration file. Anything invalid is rejected and counted, and the default stays.
inline LedConfigResult parse_led_config(std::string_view text) {
    LedConfigResult result;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        std::string_view line = detail::trim(text.substr(pos, end - pos));
        pos = end + 1;
        if (line.empty() || line.front() == '#') {
            continue;
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos) {
            ++result.rejected;
            if (result.first_error == nullptr) {
                result.first_error = "line rejected: missing '='";
            }
            continue;
        }
        const std::string_view key = detail::trim(line.substr(0, eq));
        const std::string_view val = detail::trim(line.substr(eq + 1));
        std::uint32_t n = 0;
        bool ok = false;
        if (key == "led.enabled") {
            ok = detail::parse_uint(val, 1, n);
            if (ok) {
                result.config.enabled = (n == 1);
            }
        } else if (key == "led.count") {
            ok = detail::parse_uint(val, kLedCountMax, n) && n >= 1;
            if (ok) {
                result.config.led_count = static_cast<std::uint16_t>(n);
            }
        } else if (key == "led.brightness") {
            ok = detail::parse_uint(val, 255, n);
            if (ok) {
                result.config.brightness = static_cast<std::uint8_t>(n);
            }
        } else if (key == "led.max_current_ma") {
            ok = detail::parse_uint(val, kLedCurrentCeilingMa, n);
            if (ok && n == 0) {
                // 0 mA can never be met: every LED would be off and the strip always over budget.
                ok = false;
                if (result.first_error == nullptr) {
                    result.first_error = "led.max_current_ma must be between 1 and 1000 (0 mA would keep every LED off)";
                }
            }
            if (ok) {
                result.config.max_current_ma = static_cast<std::uint16_t>(n);
            }
        } else if (key == "led.data_gpio") {
            ok = detail::parse_uint(val, kLedGpioMax, n);
            if (ok && n >= kUsbGpioFirst && n <= kUsbGpioLast) {
                ok = false;
                if (result.first_error == nullptr) {
                    result.first_error = "led.data_gpio cannot be 24 or 25 (USB port of the display)";
                }
            }
            if (ok) {
                result.config.data_gpio = static_cast<std::uint8_t>(n);
            }
        }
        if (ok) {
            ++result.applied;
        } else {
            ++result.rejected;
            if (result.first_error == nullptr) {
                result.first_error = "line rejected: unknown key or value out of range";
            }
        }
    }
    return result;
}

}  // namespace synwave::hmi
