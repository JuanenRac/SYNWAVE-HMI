// =============================================================================
// SYNWAVE - core/detail.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the pages of the screen show besides the state, read from SYNWAVE-SERVER (GET /api/v1/system, /telemetry,
// /alarms and /configs). It is shown only, never acted on. What the server does not report stays empty, and the pages
// say so: nothing is filled in.
//
// The server does not interpret the settings of its configuration (docs/API.md of the server). The audio, DAB and RDS
// pages read them by the names that the configuration files of SYNWAVE-ENCODER and SYNWAVE-MUX use (draft).
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxShownText = 96;
constexpr std::size_t kMaxReadings = 256;
constexpr std::size_t kMaxBlockers = 16;
constexpr std::size_t kMaxAlarmRows = 20;
constexpr std::size_t kMaxSettingRows = 64;

struct Reading {
    std::string id;
    std::string instance;  // module, supply, fan, rail or channel; empty when there is only one
    std::string value;     // with its unit; empty: no value, which is never shown as 0
    std::string quality;
    bool flag = false;       // a yes or no quantity: the value is "true" or "false"
    bool hardware = false;   // only a reading of origin HARDWARE is real; any other is marked as simulated
};

struct AlarmRow {
    std::string code;
    std::string severity;
    std::string source;
    std::string started;  // "YYYY-MM-DD hh:mm" of the server
    std::string updated;
    std::string acknowledged_by;
    bool active = false;
    bool latched = false;
};

// A reading of the mute circuit: none, no or yes.
enum class Flag { Unread, No, Yes };

struct Details {
    bool valid = false;  // an answer of the server, not older than 3 s
    bool simulated = false;
    std::string health;
    std::string tx_state;
    std::string rf;
    std::string transmit;
    std::vector<std::string> blockers;
    Flag command_mute = Flag::Unread;
    Flag rf_permit = Flag::Unread;
    Flag rf_silent = Flag::Unread;
    std::string mute_status;  // of the last request; empty: none
    long long generation = -1;
    std::string server_version;
    std::vector<Reading> readings;
    std::vector<AlarmRow> alarms;  // active first, newest first
    int active_alarms = 0;
    int total_alarms = 0;
    std::vector<std::pair<std::string, std::string>> settings;  // the configuration in force, in the order of the names

    // The value of a setting, or nullptr.
    const std::string* setting(std::string_view name) const {
        for (const auto& entry : settings) {
            if (entry.first == name) {
                return &entry.second;
            }
        }
        return nullptr;
    }
};

// At most `limit` bytes, never cutting a UTF-8 letter; control characters become spaces.
inline std::string shown_text(std::string_view text, std::size_t limit = kMaxShownText) {
    std::size_t end = std::min(text.size(), limit);
    while (end < text.size() && end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end;
    }
    std::string out(text.substr(0, end));
    for (char& c : out) {
        if (static_cast<unsigned char>(c) < 0x20) {
            c = ' ';
        }
    }
    return out;
}

inline std::string shown_number(double value) {
    char text[32];
    if (value >= -1e15 && value <= 1e15 && value == static_cast<double>(static_cast<long long>(value))) {
        std::snprintf(text, sizeof text, "%lld", static_cast<long long>(value));
    } else {
        std::snprintf(text, sizeof text, "%.6g", value);
    }
    return text;
}

// "2030-01-02T03:04:05.000Z" as "2030-01-02 03:04"; anything else as it came.
inline std::string shown_time(std::string_view utc) {
    if (utc.size() >= 16 && utc[10] == 'T') {
        std::string out(utc.substr(0, 16));
        out[10] = ' ';
        return out;
    }
    return shown_text(utc);
}

namespace detail {

inline const json::Value* data_of(const std::optional<json::Value>& doc) {
    if (!doc || doc->string_at("status") != "ok") {
        return nullptr;
    }
    const json::Value* data = doc->find("data");
    return data != nullptr && data->kind == json::Value::Kind::Object ? data : nullptr;
}

inline const json::Value* member(const json::Value* object, std::string_view key, json::Value::Kind kind) {
    const json::Value* value = object != nullptr ? object->find(key) : nullptr;
    return value != nullptr && value->kind == kind ? value : nullptr;
}

inline Flag flag_of(const json::Value* object, std::string_view key) {
    const json::Value* value = member(object, key, json::Value::Kind::Boolean);
    return value == nullptr ? Flag::Unread : (value->boolean ? Flag::Yes : Flag::No);
}

inline std::string value_text(const json::Value& value) {
    switch (value.kind) {
        case json::Value::Kind::Number: return shown_number(value.number);
        case json::Value::Kind::String: return shown_text(value.text);
        case json::Value::Kind::Boolean: return value.boolean ? "true" : "false";
        default: return {};
    }
}

// A value with its unit, as it is shown.
inline std::string reading_text(std::string_view id, std::string_view unit, const json::Value& value) {
    if (value.kind != json::Value::Kind::Number) {
        return value_text(value);
    }
    const double number = value.number;
    if (unit == "bool") {
        return number != 0 ? "true" : "false";
    }
    if (id == "frequency.reference_source") {
        constexpr const char* kSources[] = {"NONE", "GNSS", "EXTERNAL_10MHZ", "EXTERNAL_1PPS"};
        const bool known = number == 0 || number == 1 || number == 2 || number == 3;
        return known ? kSources[static_cast<int>(number)] : shown_number(number);
    }
    if (unit == "Hz" && number >= 1e6 && number <= 1e12) {
        char text[32];
        std::snprintf(text, sizeof text, "%.2f MHz", number / 1e6);
        return text;
    }
    std::string out = shown_number(number);
    if (unit == "degC") {
        out += " \xC2\xB0" "C";
    } else if (!unit.empty() && unit != "ratio" && unit != "count" && unit != "enum") {
        out += " " + shown_text(unit, 16);
    }
    return out;
}

}  // namespace detail

// Each answer is read on its own: one that is missing or not understood leaves its part empty. Without the system
// answer nothing is valid.
inline Details parse_details(std::string_view system_body, std::string_view telemetry_body, std::string_view alarms_body,
                             std::string_view configs_body) {
    using Kind = json::Value::Kind;
    Details d;
    const auto system = json::parse(system_body);
    const json::Value* sys = detail::data_of(system);
    if (sys == nullptr) {
        return d;
    }
    d.valid = true;
    d.health = shown_text(sys->string_at("health"));
    const json::Value* simulated = detail::member(sys, "simulated", Kind::Boolean);
    d.simulated = simulated != nullptr && simulated->boolean;
    if (const json::Value* generation = detail::member(sys, "config_generation", Kind::Number)) {
        if (generation->number >= 0 && generation->number <= 9e15) {
            d.generation = static_cast<long long>(generation->number);
        }
    }
    if (const json::Value* tx = detail::member(sys, "transmitter", Kind::Object)) {
        d.tx_state = shown_text(tx->string_at("state"));
        d.rf = shown_text(tx->string_at("rf_condition"));
        d.transmit = shown_text(tx->string_at("transmit"));
        if (const json::Value* list = detail::member(tx, "blockers", Kind::Array)) {
            for (const json::Value& item : list->items) {
                if (item.kind == Kind::String && d.blockers.size() < kMaxBlockers) {
                    d.blockers.push_back(shown_text(item.text));
                }
            }
        }
        const json::Value* feedback = detail::member(tx, "mute_feedback", Kind::Object);
        d.command_mute = detail::flag_of(feedback, "command_mute");
        d.rf_permit = detail::flag_of(feedback, "rf_permit");
        d.rf_silent = detail::flag_of(feedback, "rf_silent");
        if (const json::Value* request = detail::member(tx, "mute_request", Kind::Object)) {
            d.mute_status = shown_text(request->string_at("status"));
        }
    }

    const auto telemetry = json::parse(telemetry_body);
    if (const json::Value* list = detail::member(detail::data_of(telemetry), "readings", Kind::Array)) {
        for (const json::Value& item : list->items) {
            if (d.readings.size() >= kMaxReadings) {
                break;
            }
            Reading r;
            r.id = shown_text(item.string_at("metric_id"));
            r.quality = shown_text(item.string_at("quality"));
            if (r.id.empty()) {
                continue;
            }
            r.instance = shown_text(item.string_at("instance"), 24);
            r.hardware = item.string_at("origin") == "HARDWARE";
            const std::string_view unit = item.string_at("unit");
            r.flag = unit == "bool";
            if (const json::Value* value = item.find("value")) {
                r.value = detail::reading_text(r.id, unit, *value);
            }
            d.readings.push_back(std::move(r));
        }
    }

    const auto alarms = json::parse(alarms_body);
    if (const json::Value* list = detail::member(detail::data_of(alarms), "alarms", Kind::Array)) {
        for (const json::Value& item : list->items) {
            const json::Value* active = detail::member(&item, "active", Kind::Boolean);
            if (active == nullptr) {
                continue;
            }
            AlarmRow a;
            a.active = active->boolean;
            const json::Value* latched = detail::member(&item, "latched", Kind::Boolean);
            a.latched = latched != nullptr && latched->boolean;
            a.code = shown_text(item.string_at("code"));
            a.severity = shown_text(item.string_at("severity"));
            a.source = shown_text(item.string_at("source"));
            a.started = shown_time(item.string_at("started_at"));
            a.updated = shown_time(item.string_at("updated_at"));
            a.acknowledged_by = shown_text(item.string_at("acknowledged_by"));
            ++d.total_alarms;
            d.active_alarms += a.active ? 1 : 0;
            d.alarms.push_back(std::move(a));
        }
        std::stable_sort(d.alarms.begin(), d.alarms.end(), [](const AlarmRow& a, const AlarmRow& b) {
            return a.active != b.active ? a.active : a.updated > b.updated;
        });
        if (d.alarms.size() > kMaxAlarmRows) {
            d.alarms.resize(kMaxAlarmRows);
        }
    }

    const auto configs = json::parse(configs_body);
    if (const json::Value* settings = detail::member(detail::data_of(configs), "settings", Kind::Object)) {
        for (const auto& entry : settings->members) {
            if (d.settings.size() < kMaxSettingRows) {
                d.settings.emplace_back(shown_text(entry.first), detail::value_text(entry.second));
            }
        }
        std::sort(d.settings.begin(), d.settings.end());
    }
    return d;
}

// The readings of one quantity, in the order of the server.
inline std::vector<const Reading*> readings_of(const Details& d, std::string_view id) {
    std::vector<const Reading*> out;
    for (const Reading& r : d.readings) {
        if (r.id == id) {
            out.push_back(&r);
        }
    }
    return out;
}

// What changes when the configuration of the server can have changed: its start and the generation in the answer of
// GET /api/v1/system.
inline std::string configuration_of(std::string_view system_body) {
    const auto doc = json::parse(system_body);
    if (!doc) {
        return {};
    }
    const json::Value* generation = detail::member(&*doc, "config_generation", json::Value::Kind::Number);
    return std::string(doc->string_at("system_boot_id")) + "/" + (generation != nullptr ? shown_number(generation->number) : "");
}

// The version of GET /api/info, or empty.
inline std::string parse_server_version(std::string_view info_body) {
    const auto doc = json::parse(info_body);
    return doc ? shown_text(doc->string_at("version"), 24) : std::string();
}

// The programme identification of RDS is a hexadecimal code; a whole number is shown as one.
inline std::string shown_pi(const std::string& value) {
    if (value.empty() || value.size() > 5) {
        return value;
    }
    unsigned long number = 0;
    for (char c : value) {
        if (c < '0' || c > '9') {
            return value;
        }
        number = number * 10 + static_cast<unsigned long>(c - '0');
    }
    if (number > 0xFFFF) {
        return value;
    }
    char text[8];
    std::snprintf(text, sizeof text, "%04lX", number);
    return text;
}

// "d h min" of a time in seconds.
inline std::string shown_uptime(std::uint64_t seconds) {
    const std::uint64_t minutes = seconds / 60;
    std::string out;
    if (minutes >= 24 * 60) {
        out = std::to_string(minutes / (24 * 60)) + " d ";
    }
    if (minutes >= 60) {
        out += std::to_string(minutes / 60 % 24) + " h ";
    }
    return out + std::to_string(minutes % 60) + " min";
}

}  // namespace synwave::hmi
