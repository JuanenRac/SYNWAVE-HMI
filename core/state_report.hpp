// =============================================================================
// SYNWAVE - core/state_report.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The STATE message and what the front panel shows for it. The compute module decides the state; the panel only
// turns it into a view. Without data, or with data older than 3 s, no healthy state is ever shown.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "freshness.hpp"
#include "json.hpp"
#include "led_effects.hpp"
#include "menu.hpp"

namespace synwave::hmi {

constexpr std::uint32_t kStaleAfterMs = 3000;

struct StateReport {
    std::string state = "UNKNOWN";  // canonical state name of the equipment
    std::string rf = "UNKNOWN";     // MUTED, ACTIVE, FAULT-MUTED or UNKNOWN
    std::string alarm = "UNKNOWN";  // highest active severity: NONE, INFO, WARNING, ERROR, CRITICAL or UNKNOWN
    bool mute_requested = false;    // a mute was asked for and accepted, and the equipment has not left service
    std::uint32_t age_ms = 0;       // age of the data when the message was sent
    int commissioned = -1;          // whether the equipment was ever set up: -1 not said, 0 no, 1 yes
    int modes = -1;                 // what is switched on (kModeFm | kModeDab): -1 not said
    std::shared_ptr<const FactoryProfile> equipment;  // of the factory; null: not said, everything is available
};

inline std::string to_json(const StateReport& r) {
    return "{\"state\":" + json::quote(r.state) + ",\"rf\":" + json::quote(r.rf) + ",\"alarm\":" + json::quote(r.alarm) +
           ",\"mute_requested\":" + (r.mute_requested ? "true" : "false") + ",\"age_ms\":" + std::to_string(r.age_ms) +
           (r.commissioned < 0 ? std::string() : std::string(",\"commissioned\":") + (r.commissioned != 0 ? "true" : "false")) +
           (r.modes < 0 ? std::string()
                        : std::string(",\"fm_on\":") + ((r.modes & kModeFm) != 0 ? "true" : "false") + ",\"dab_on\":" +
                              ((r.modes & kModeDab) != 0 ? "true" : "false")) +
           (r.equipment == nullptr ? std::string() : ",\"equipment\":" + to_json(*r.equipment)) + "}";
}

// nullopt unless state, rf, alarm and age_ms are all there with the right type.
inline std::optional<StateReport> parse_state_report(std::string_view payload) {
    const std::optional<json::Value> doc = json::parse(payload);
    if (!doc || doc->kind != json::Value::Kind::Object) {
        return std::nullopt;
    }
    const json::Value* age = doc->find("age_ms");
    StateReport r;
    r.state = doc->string_at("state");
    r.rf = doc->string_at("rf");
    r.alarm = doc->string_at("alarm");
    if (r.state.empty() || r.rf.empty() || r.alarm.empty() || age == nullptr || age->kind != json::Value::Kind::Number ||
        !(age->number >= 0 && age->number <= 4e9)) {
        return std::nullopt;
    }
    r.age_ms = static_cast<std::uint32_t>(age->number);
    const json::Value* mute = doc->find("mute_requested");
    r.mute_requested = mute != nullptr && mute->kind == json::Value::Kind::Boolean && mute->boolean;
    const json::Value* set_up = doc->find("commissioned");
    if (set_up != nullptr && set_up->kind == json::Value::Kind::Boolean) {
        r.commissioned = set_up->boolean ? 1 : 0;
    }
    // both or neither: half an answer would hide pages that are in use
    const json::Value* fm = doc->find("fm_on");
    const json::Value* dab = doc->find("dab_on");
    if (fm != nullptr && fm->kind == json::Value::Kind::Boolean && dab != nullptr && dab->kind == json::Value::Kind::Boolean) {
        r.modes = (fm->boolean ? kModeFm : 0) | (dab->boolean ? kModeDab : 0);
    }
    if (const json::Value* made = doc->find("equipment")) {
        r.equipment = equipment_from(*made);
    }
    return r;
}

// View of the LEDs for a report received `elapsed_ms` ago. Priority: unknown, alarm, RF mute, transmitting, standby.
// States that are not listed here (start-up, configuration, arming request, recovery) and contradictions between the
// state and the RF reading are shown as unknown.
inline EquipmentState panel_state(const std::optional<StateReport>& report, std::uint64_t elapsed_ms) {
    if (!report) {
        return EquipmentState::Unknown;
    }
    const std::uint64_t age = report->age_ms + elapsed_ms;
    const std::uint32_t clamped = age > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<std::uint32_t>(age);
    if (shown(true, clamped, kStaleAfterMs) != Shown::Valid) {
        return EquipmentState::Unknown;
    }
    const std::string& s = report->state;
    const std::string& rf = report->rf;
    const std::string& a = report->alarm;
    const bool tx = s == "TX_ACTIVE";
    const bool armed = s == "ARMED_MUTED";
    const bool fault = s == "FAULT_LATCHED";
    const bool ready = s == "DISARMED_READY";
    const bool alarm_known = a == "NONE" || a == "INFO" || a == "WARNING" || a == "ERROR" || a == "CRITICAL";
    if (!(tx || armed || fault || ready) || !alarm_known) {
        return EquipmentState::Unknown;
    }
    if (fault || a == "ERROR" || a == "CRITICAL" || rf == "FAULT-MUTED") {
        return EquipmentState::Alarm;
    }
    if (rf != "MUTED" && !(rf == "ACTIVE" && tx)) {
        return EquipmentState::Unknown;  // RF not read, or RF on while the state says it cannot be
    }
    if (armed || (tx && (report->mute_requested || rf == "MUTED"))) {
        return EquipmentState::RfMuted;
    }
    return tx ? EquipmentState::Transmitting : EquipmentState::Standby;
}

}  // namespace synwave::hmi
