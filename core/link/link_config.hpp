// =============================================================================
// SYNWAVE - core/link/link_config.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Settings of synwave-hmi-link, read from its configuration file (key=value lines).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "led_config.hpp"
#include "panel_settings.hpp"

namespace synwave::hmi {

struct LinkConfig {
    std::string port = "/dev/synwave-hmi";
    std::string server_address = "127.0.0.1";  // plain HTTP: only this computer (127.x.x.x)
    std::uint16_t server_port = 8470;
    std::string token_file;              // token of a user with the right to read; never written in this file
    std::uint32_t poll_ms = 1000;        // 200..2000, so that the state never looks old between two polls
    std::string supervisor_socket;       // local socket of the supervisor; empty: none, a mute is answered as failed
    std::uint32_t supervisor_timeout_ms = 500;  // 50..2000, under the 3 s the display waits
    bool send_settings = true;  // CONFIG to the display; false: nothing of `panel` is sent and no LED_STATE asked
    PanelSettings panel;        // the factory values are those the display already has
};

struct LinkConfigResult {
    LinkConfig config;
    std::uint32_t rejected = 0;  // unknown keys and bad values (the default is kept)
};

inline LinkConfigResult parse_link_config(std::string_view text) {
    LinkConfigResult result;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        const std::string_view line = detail::trim(text.substr(pos, end - pos));
        pos = end + 1;
        if (line.empty() || line.front() == '#') {
            continue;
        }
        const std::size_t eq = line.find('=');
        const std::string_view key = eq == std::string_view::npos ? line : detail::trim(line.substr(0, eq));
        const std::string_view val = eq == std::string_view::npos ? std::string_view() : detail::trim(line.substr(eq + 1));
        std::uint32_t n = 0;
        if (key == "link.port" && !val.empty()) {
            result.config.port = val;
        } else if (key == "server.address" && val.substr(0, 4) == "127.") {
            result.config.server_address = val;
        } else if (key == "server.port" && detail::parse_uint(val, 65535, n) && n > 0) {
            result.config.server_port = static_cast<std::uint16_t>(n);
        } else if (key == "server.token_file" && !val.empty()) {
            result.config.token_file = val;
        } else if (key == "server.poll_ms" && detail::parse_uint(val, 2000, n) && n >= 200) {
            result.config.poll_ms = n;
        } else if (key == "supervisor.socket" && val.size() > 1 && val.size() <= 100 && val.front() == '/') {
            result.config.supervisor_socket = val;
        } else if (key == "supervisor.timeout_ms" && detail::parse_uint(val, 2000, n) && n >= 50) {
            result.config.supervisor_timeout_ms = n;
        } else if (key == "panel.config" && detail::parse_uint(val, 1, n)) {
            result.config.send_settings = n == 1;
        } else if (key == "panel.session_idle_s" && detail::parse_uint(val, kIdleLongestS, n) && (n == 0 || n >= kIdleShortestS)) {
            result.config.panel.session_idle_s = n;
        } else if (key == "led.enabled" && detail::parse_uint(val, 1, n)) {
            result.config.panel.led_enabled = n == 1;
        } else if (key == "led.brightness" && detail::parse_uint(val, 255, n)) {
            result.config.panel.brightness = static_cast<std::uint8_t>(n);
        } else if (key == "led.max_current_ma" && detail::parse_uint(val, kLedCurrentCeilingMa, n) && n > 0) {
            result.config.panel.max_current_ma = static_cast<std::uint16_t>(n);
        } else if (key == "led.report" && detail::parse_uint(val, 1, n)) {
            result.config.panel.led_report = n == 1;
        } else {
            ++result.rejected;
        }
    }
    return result;
}

}  // namespace synwave::hmi
