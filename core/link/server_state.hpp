// =============================================================================
// SYNWAVE - core/link/server_state.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Turns the answers of SYNWAVE-SERVER (GET /api/v1/system, /telemetry and /alarms) into a STATE report. Anything
// missing, old or not understood becomes UNKNOWN.
#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "json.hpp"
#include "state_report.hpp"

namespace synwave::hmi {

namespace detail {

// The `data` object of an answer with status ok.
inline std::optional<json::Value> answer_data(std::string_view body) {
    const std::optional<json::Value> doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return std::nullopt;
    }
    const json::Value* data = doc->find("data");
    if (data == nullptr || data->kind != json::Value::Kind::Object) {
        return std::nullopt;
    }
    return *data;
}

}  // namespace detail

// The server names the states of the transmitter differently from the panel. READY_MUTED covers both "ready" and
// "armed with the RF muted" there, so the more cautious one is shown. The server has no name for DISARMED_READY:
// STOPPED is read as that only when the health is one of a running subsystem.
inline StateReport report_from_server(std::string_view system_body, std::string_view telemetry_body, std::string_view alarms_body) {
    const StateReport unknown;
    const auto system = detail::answer_data(system_body);
    const auto telemetry = detail::answer_data(telemetry_body);
    const auto alarms = detail::answer_data(alarms_body);
    if (!system || !telemetry || !alarms) {
        return unknown;
    }
    const json::Value* transmitter = system->find("transmitter");
    const json::Value* readings = telemetry->find("readings");
    const json::Value* list = alarms->find("alarms");
    if (transmitter == nullptr || readings == nullptr || readings->kind != json::Value::Kind::Array || readings->items.empty() ||
        list == nullptr || list->kind != json::Value::Kind::Array) {
        return unknown;
    }

    // Age of the oldest reading; a reading without an age was never taken.
    double age = 0;
    for (const json::Value& reading : readings->items) {
        const json::Value* a = reading.find("age_ms");
        if (a == nullptr || a->kind != json::Value::Kind::Number || !(a->number >= 0 && a->number <= 4e9)) {
            return unknown;
        }
        age = std::max(age, a->number);
    }

    int worst = 0;
    static const char* const kSeverities[] = {"NONE", "INFO", "WARNING", "ERROR", "CRITICAL"};
    for (const json::Value& alarm : list->items) {
        const json::Value* active = alarm.find("active");
        if (active == nullptr || active->kind != json::Value::Kind::Boolean) {
            return unknown;
        }
        if (!active->boolean) {
            continue;
        }
        const std::string_view severity = alarm.string_at("severity");
        int level = 0;
        for (int i = 1; i < 5; ++i) {
            if (severity == kSeverities[i]) {
                level = i;
            }
        }
        if (level == 0) {
            return unknown;
        }
        worst = std::max(worst, level);
    }

    const std::string_view health = system->string_at("health");
    const bool running = health == "ONLINE" || health == "DEGRADED" || health == "WARNING" || health == "MAINTENANCE";
    if (!running && health != "ERROR" && health != "CRITICAL") {
        return unknown;
    }
    if (health == "ERROR" || health == "CRITICAL") {
        worst = std::max(worst, health == "ERROR" ? 3 : 4);
    }

    const std::string_view state = transmitter->string_at("state");
    StateReport r;
    if (state == "TX_ACTIVE" || state == "STOPPING") {
        r.state = "TX_ACTIVE";
    } else if (state == "FAULT_MUTED") {
        r.state = "FAULT_LATCHED";
    } else if (state == "RECOVERY_REQUIRED") {
        r.state = "RECOVERY_CHECK";
    } else if (state == "READY_MUTED") {
        r.state = "ARMED_MUTED";
    } else if (state == "VALIDATING") {
        r.state = "CONFIG_VALIDATING";
    } else if (state == "PREPARING") {
        r.state = "CONFIG_PREPARING";
    } else if (state == "STOPPED" && running) {
        r.state = "DISARMED_READY";
    } else {
        return unknown;
    }
    const std::string_view rf = transmitter->string_at("rf_condition");
    r.rf = rf == "MUTED" || rf == "ACTIVE" || rf == "FAULT-MUTED" ? std::string(rf) : "UNKNOWN";
    r.alarm = kSeverities[worst];
    r.age_ms = static_cast<std::uint32_t>(age);
    return r;
}

// Keeps the last report and adds to its age the time since it arrived.
class CachedSource final {
public:
    void set(const StateReport& report, std::uint64_t now_ms) {
        report_ = report;
        at_ms_ = now_ms;
    }
    StateReport get(std::uint64_t now_ms) const {
        StateReport r = report_;
        const std::uint64_t age = r.age_ms + (now_ms - at_ms_);
        r.age_ms = static_cast<std::uint32_t>(std::min<std::uint64_t>(age, 0xFFFFFFFFull));
        return r;
    }

private:
    StateReport report_;
    std::uint64_t at_ms_ = 0;
};

}  // namespace synwave::hmi
