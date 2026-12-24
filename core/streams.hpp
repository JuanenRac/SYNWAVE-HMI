// =============================================================================
// SYNWAVE - core/streams.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The DAB+ streaming stations as SYNWAVE-SERVER reports them (GET /api/stations), only shown: the list, the source of
// each one, its audio levels and its alarms. They are added and changed in SYNWAVE-STUDIO. What the server does not
// report stays empty: a station without audio has no level, not a level of zero.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "detail.hpp"
#include "screen_text.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxStations = 16;  // of one multiplex
constexpr std::size_t kMaxStationAlarms = 8;
constexpr float kMeterFloor = -60.0f;  // dBFS, the empty end of a meter

struct StationAlarm {
    std::string code;
    bool critical = false;
    bool operator==(const StationAlarm& o) const { return code == o.code && critical == o.critical; }
};

struct StreamStation {
    int id = -1;
    std::string name;
    std::string on_air;  // main, backup, file, silence or off
    std::string title;   // what the stream says it plays
    bool enabled = true;
    std::optional<float> peak_left, peak_right, rms_left, rms_right;  // dBFS
    std::vector<StationAlarm> alarms;
};

struct StreamsView {
    bool loaded = false;   // the server answered
    bool enabled = false;  // it has a station service
    std::string block;     // the DAB block of the multiplex
    std::string ensemble;  // its label
    std::string chain;     // state of the multiplexer, empty when not said
    int used_cu = -1;
    int total_cu = -1;
    std::vector<StationAlarm> alarms;  // of the multiplex itself, not of one station
    std::vector<StreamStation> stations;
};

// The words of the screen for where a station takes its audio from; Text::count for one it does not know.
inline Text source_text(std::string_view on_air) {
    if (on_air == "main") return Text::st_main;
    if (on_air == "backup") return Text::st_backup;
    if (on_air == "file") return Text::st_file;
    if (on_air == "silence") return Text::w_silence;
    if (on_air == "off") return Text::st_off;
    return Text::count;
}

// The words of the screen for an alarm of a station; Text::count: its code is shown as the server writes it.
inline Text station_alarm_text(std::string_view code) {
    if (code == "SILENCE") return Text::w_silence;
    if (code == "BACKUP") return Text::st_backup;
    if (code == "FILE") return Text::st_file;
    if (code == "DEAD_AIR") return Text::al_dead_air;
    if (code == "ENCODER") return Text::al_encoder;
    if (code == "MUX_INPUT") return Text::al_mux_input;
    if (code == "CHAIN") return Text::al_chain;
    return Text::count;
}

// The words of the screen for the state of the multiplexer; Text::count for one it does not know, which is shown as
// the server writes it.
inline Text chain_text(std::string_view state) {
    if (state == "starting") return Text::mux_starting;
    if (state == "running") return Text::mux_running;
    if (state == "degraded") return Text::mux_degraded;
    if (state == "stopped") return Text::mux_stopped;
    return Text::count;
}

// Where the meter stands for a level in dBFS, from 0 (the floor, or no level) to 100 (full scale).
inline int meter_of(const std::optional<float>& level) {
    if (!level) {
        return 0;
    }
    return static_cast<int>(std::lround((std::clamp(*level, kMeterFloor, 0.0f) - kMeterFloor) * 100 / -kMeterFloor));
}

namespace detail {

inline std::optional<float> level_of(const json::Value* levels, std::string_view key) {
    const json::Value* value = member(levels, key, json::Value::Kind::Number);
    if (value == nullptr || !std::isfinite(value->number)) {
        return std::nullopt;
    }
    return static_cast<float>(std::clamp(value->number, -200.0, 20.0));
}

inline int count_of(const json::Value* object, std::string_view key) {
    const json::Value* value = member(object, key, json::Value::Kind::Number);
    return value != nullptr && value->number >= 0 && value->number <= 100000 ? static_cast<int>(value->number) : -1;
}

inline StationAlarm station_alarm(const json::Value& item) {
    return {shown_text(item.string_at("code"), 24), item.string_at("severity") == "critical"};
}

}  // namespace detail

inline StreamsView parse_streams(std::string_view body) {
    using Kind = json::Value::Kind;
    StreamsView out;
    const auto doc = json::parse(body);
    const json::Value* data = detail::data_of(doc);
    if (data == nullptr || detail::member(data, "enabled", Kind::Boolean) == nullptr) {
        return out;
    }
    out.enabled = detail::flag_of(data, "enabled") == Flag::Yes;
    const json::Value* report = detail::member(data, "report", Kind::Object);
    if (!out.enabled) {
        out.loaded = true;
        return out;
    }
    const json::Value* list = detail::member(report, "stations", Kind::Array);
    if (list == nullptr) {
        return out;  // enabled and no report: not an answer to show
    }
    out.loaded = true;
    out.block = shown_text(report->string_at("channel"), 8);
    if (const json::Value* ensemble = detail::member(report, "ensemble", Kind::Object)) {
        out.ensemble = shown_text(ensemble->string_at("label"), 32);
    }
    if (const json::Value* chain = detail::member(report, "chain", Kind::Object)) {
        out.chain = shown_text(chain->string_at("state"), 24);
    }
    const json::Value* capacity = detail::member(report, "capacity", Kind::Object);
    out.used_cu = detail::count_of(capacity, "used");
    out.total_cu = detail::count_of(capacity, "total");
    if (const json::Value* alarms = detail::member(report, "alarms", Kind::Array)) {
        for (const json::Value& item : alarms->items) {
            // the alarms of one station are listed with that station
            if (detail::member(&item, "station", Kind::Number) == nullptr && out.alarms.size() < kMaxStationAlarms) {
                out.alarms.push_back(detail::station_alarm(item));
            }
        }
    }
    for (const json::Value& item : list->items) {
        if (out.stations.size() >= kMaxStations || item.kind != Kind::Object) {
            continue;
        }
        StreamStation station;
        station.id = detail::count_of(&item, "id");
        station.name = shown_text(item.string_at("name"), 64);
        station.on_air = shown_text(item.string_at("on_air"), 16);
        station.title = shown_text(item.string_at("title"), 96);
        station.enabled = detail::flag_of(&item, "enabled") != Flag::No;
        const json::Value* levels = detail::member(&item, "levels", Kind::Object);
        station.peak_left = detail::level_of(levels, "peak_l");
        station.peak_right = detail::level_of(levels, "peak_r");
        station.rms_left = detail::level_of(levels, "rms_l");
        station.rms_right = detail::level_of(levels, "rms_r");
        if (const json::Value* alarms = detail::member(&item, "alarms", Kind::Array)) {
            for (const json::Value& alarm : alarms->items) {
                if (station.alarms.size() < kMaxStationAlarms) {
                    station.alarms.push_back(detail::station_alarm(alarm));
                }
            }
        }
        out.stations.push_back(std::move(station));
    }
    return out;
}

}  // namespace synwave::hmi
