// =============================================================================
// SYNWAVE - core/panel_settings.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The two messages of the USB link that are about the display itself (draft, docs/USB_PROTOCOL.md): CONFIG, the
// settings the equipment gives to the display, and LED_STATE, what the display says its front LEDs are doing.
// Both ends use this file.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "json.hpp"
#include "led_config.hpp"
#include "led_effects.hpp"
#include "protocol.hpp"

namespace synwave::hmi {

constexpr std::uint32_t kConfigVersion = 1;
constexpr std::uint32_t kIdleShortestS = 60;
constexpr std::uint32_t kIdleLongestS = 1800;

// What CONFIG carries. The number of LEDs and their data pin belong to the board and are not sent.
struct PanelSettings {
    bool led_enabled = true;
    std::uint8_t brightness = 64;
    std::uint16_t max_current_ma = kLedCurrentCeilingMa;
    bool led_report = true;            // ask the display for LED_STATE every second
    std::uint32_t session_idle_s = 0;  // 0: not sent, the display keeps its own lock time
    bool operator==(const PanelSettings& o) const {
        return led_enabled == o.led_enabled && brightness == o.brightness && max_current_ma == o.max_current_ma &&
               led_report == o.led_report && session_idle_s == o.session_idle_s;
    }
};

// CRC-32C of the values themselves: it names this set of settings, so that the answer says which one was applied.
inline std::uint32_t settings_crc(const PanelSettings& s) {
    return crc32c(std::to_string(s.led_enabled) + ';' + std::to_string(s.brightness) + ';' + std::to_string(s.max_current_ma) + ';' +
                  std::to_string(s.led_report) + ';' + std::to_string(s.session_idle_s));
}

inline std::string config_json(const PanelSettings& s) {
    const auto flag = [](bool on) { return std::string(on ? "true" : "false"); };
    std::string out = "{\"version\":" + std::to_string(kConfigVersion) + ",\"crc\":" + std::to_string(settings_crc(s)) +
                      ",\"led\":{\"enabled\":" + flag(s.led_enabled) + ",\"brightness\":" + std::to_string(s.brightness) +
                      ",\"max_current_ma\":" + std::to_string(s.max_current_ma) + ",\"report\":" + flag(s.led_report) + "}";
    if (s.session_idle_s != 0) {
        out += ",\"session_idle_s\":" + std::to_string(s.session_idle_s);
    }
    return out + "}";
}

namespace detail {

// A whole number of the object between the two limits.
inline std::optional<std::uint32_t> whole(const json::Value* object, std::string_view key, std::uint32_t low, std::uint32_t high) {
    const json::Value* v = object == nullptr ? nullptr : object->find(key);
    if (v == nullptr || v->kind != json::Value::Kind::Number || !(v->number >= low && v->number <= high) ||
        v->number != static_cast<double>(static_cast<std::uint32_t>(v->number))) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(v->number);
}

inline std::optional<bool> truth(const json::Value* object, std::string_view key) {
    const json::Value* v = object == nullptr ? nullptr : object->find(key);
    if (v == nullptr || v->kind != json::Value::Kind::Boolean) {
        return std::nullopt;
    }
    return v->boolean;
}

}  // namespace detail

// The settings of a CONFIG payload. Nothing when the version is another, a value is missing or out of range, or the
// CRC is not that of the values: the display then changes nothing.
inline std::optional<PanelSettings> parse_config(std::string_view payload) {
    const std::optional<json::Value> doc = json::parse(payload);
    if (!doc || detail::whole(&*doc, "version", kConfigVersion, kConfigVersion) == std::nullopt) {
        return std::nullopt;
    }
    const json::Value* led = doc->find("led");
    const auto enabled = detail::truth(led, "enabled");
    const auto report = detail::truth(led, "report");
    const auto brightness = detail::whole(led, "brightness", 0, 255);
    const auto current = detail::whole(led, "max_current_ma", 1, kLedCurrentCeilingMa);
    const auto crc = detail::whole(&*doc, "crc", 0, 0xFFFFFFFFu);
    if (!enabled || !report || !brightness || !current || !crc) {
        return std::nullopt;
    }
    PanelSettings out;
    out.led_enabled = *enabled;
    out.led_report = *report;
    out.brightness = static_cast<std::uint8_t>(*brightness);
    out.max_current_ma = static_cast<std::uint16_t>(*current);
    if (doc->find("session_idle_s") != nullptr) {
        const auto idle = detail::whole(&*doc, "session_idle_s", kIdleShortestS, kIdleLongestS);
        if (!idle) {
            return std::nullopt;
        }
        out.session_idle_s = *idle;
    }
    if (settings_crc(out) != *crc) {
        return std::nullopt;
    }
    return out;
}

// What the display says of its front LEDs. Without a strip driver nothing is lit and it says so.
struct LedReport {
    std::string state = "unknown";  // standby, transmitting, rf_muted, alarm or unknown
    std::string color = "off";      // white, silver, red or off
    std::uint8_t brightness = 0;    // applied
    std::uint32_t current_ma = 0;   // estimated
    bool driver = false;            // there is a strip driver behind these figures
};

inline const char* led_state_key(EquipmentState state) {
    switch (state) {
        case EquipmentState::Standby: return "standby";
        case EquipmentState::Transmitting: return "transmitting";
        case EquipmentState::RfMuted: return "rf_muted";
        case EquipmentState::Alarm: return "alarm";
        default: return "unknown";
    }
}

// The report of a strip that runs with `config` and shows `state`; `current_ma` is the estimate of the frame sent.
inline LedReport led_report_of(EquipmentState state, const LedConfig& config, std::uint32_t current_ma) {
    LedReport out;
    out.state = led_state_key(state);
    out.driver = true;
    out.current_ma = current_ma;
    if (config.enabled) {
        out.brightness = config.brightness;
        const Rgb color = effect_for(state).color;
        out.color = color == kRed ? "red" : (color == kWhite ? "white" : (color == kSilver ? "silver" : "off"));
    }
    return out;
}

inline std::string led_state_json(const LedReport& r) {
    return "{\"state\":" + json::quote(r.state) + ",\"color\":" + json::quote(r.color) + ",\"brightness\":" + std::to_string(r.brightness) +
           ",\"current_ma\":" + std::to_string(r.current_ma) + ",\"driver\":" + (r.driver ? "true" : "false") + "}";
}

inline std::optional<LedReport> parse_led_state(std::string_view payload) {
    const std::optional<json::Value> doc = json::parse(payload);
    if (!doc) {
        return std::nullopt;
    }
    const auto brightness = detail::whole(&*doc, "brightness", 0, 255);
    const auto current = detail::whole(&*doc, "current_ma", 0, 100000);
    const auto driver = detail::truth(&*doc, "driver");
    const std::string_view state = doc->string_at("state");
    const std::string_view color = doc->string_at("color");
    if (!brightness || !current || !driver || state.empty() || state.size() > 16 || color.empty() || color.size() > 8) {
        return std::nullopt;
    }
    LedReport out;
    out.state = state;
    out.color = color;
    out.brightness = static_cast<std::uint8_t>(*brightness);
    out.current_ma = *current;
    out.driver = *driver;
    return out;
}

}  // namespace synwave::hmi
