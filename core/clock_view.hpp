// =============================================================================
// SYNWAVE - core/clock_view.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The clock of the screen. The screen has no network of its own: the computer gives the time, the time zone and where
// the time comes from (GET /api/v1/time), and the screen only counts on from the last answer. The source is the internet
// time or the clock of the computer as it is; a time of the computer that is not synchronised is shown with a mark.
// With no time at all, or once the answer is old, none is shown.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

constexpr const char* kClockPath = "/api/v1/time";
constexpr const char* kClockZonesPath = "/api/v1/time/zones";
constexpr std::uint64_t kClockReadMs = 30000;
constexpr std::uint64_t kClockRetryMs = 3000;  // the computer answers and has no time yet (it is asking the internet)
constexpr std::uint64_t kClockOldMs = 150000;  // after this without an answer the time is not shown

struct ClockView {
    bool valid = false;  // the computer answered
    bool synced = false;
    std::int64_t utc_ms = 0;
    int offset_minutes = 0;  // of the zone, summer time included
    std::string zone;
    std::string zone_chosen;  // empty: the one of the computer
    std::string machine_zone;
    std::string ntp_server;
    bool internet = true;
    std::uint64_t read_ms = 0;  // of the screen, when the answer came
};

// The answers of the clock routes come inside the envelope of the API: {"status":"ok",...,"data":{...}}. Null otherwise.
inline const json::Value* clock_data(const std::optional<json::Value>& doc) {
    if (!doc || doc->string_at("status") != "ok") {
        return nullptr;
    }
    const json::Value* data = doc->find("data");
    return data != nullptr && data->kind == json::Value::Kind::Object ? data : nullptr;
}

inline ClockView parse_clock(std::string_view body, std::uint64_t read_ms) {
    using Kind = json::Value::Kind;
    ClockView out;
    const auto parsed = json::parse(body);
    const json::Value* doc = clock_data(parsed);
    if (doc == nullptr || doc->find("synced") == nullptr) {
        return out;
    }
    const auto flag = [doc](const char* key) {
        const json::Value* v = doc->find(key);
        return v != nullptr && v->kind == Kind::Boolean && v->boolean;
    };
    const json::Value* utc = doc->find("utc_ms");
    const json::Value* offset = doc->find("offset_minutes");
    out.valid = true;
    const bool given = utc != nullptr && utc->kind == Kind::Number && utc->number > 0 && utc->number < 1e14;
    out.synced = given && flag("synced");
    out.utc_ms = given ? static_cast<std::int64_t>(utc->number) : 0;
    if (offset != nullptr && offset->kind == Kind::Number && offset->number >= -1440 && offset->number <= 1440) {
        out.offset_minutes = static_cast<int>(offset->number);
    }
    out.zone = std::string(doc->string_at("zone"));
    out.zone_chosen = std::string(doc->string_at("zone_chosen"));
    out.machine_zone = std::string(doc->string_at("machine_zone"));
    out.ntp_server = std::string(doc->string_at("ntp_server"));
    out.internet = flag("internet");
    out.read_ms = read_ms;
    return out;
}

// Minutes since midnight in the zone, or -1 when there is no time to show.
inline int clock_minute(const ClockView& clock, std::uint64_t now_ms) {
    if (!clock.valid || clock.utc_ms <= 0 || now_ms < clock.read_ms || now_ms - clock.read_ms > kClockOldMs) {
        return -1;
    }
    const std::int64_t local = clock.utc_ms + static_cast<std::int64_t>(now_ms - clock.read_ms) + clock.offset_minutes * 60000LL;
    return static_cast<int>((local / 60000) % 1440);
}

inline std::string clock_words(int minute) {
    if (minute < 0 || minute >= 1440) {
        return {};
    }
    char out[8];
    std::snprintf(out, sizeof(out), "%02d:%02d", minute / 60, minute % 60);
    return out;
}

inline std::vector<std::string> parse_zones(std::string_view body) {
    using Kind = json::Value::Kind;
    std::vector<std::string> out;
    const auto parsed = json::parse(body);
    const json::Value* doc = clock_data(parsed);
    const json::Value* zones = doc != nullptr ? doc->find("zones") : nullptr;
    if (zones == nullptr || zones->kind != Kind::Array) {
        return out;
    }
    for (const json::Value& zone : zones->items) {
        if (zone.kind == Kind::String && !zone.text.empty() && zone.text.size() <= 64 && zone.text.find('\n') == std::string::npos) {
            out.push_back(zone.text);
        }
    }
    return out;
}

// "Europe/Madrid" is chosen in two steps: the region and then the place. A zone without a region is its own.
inline std::string zone_region(std::string_view zone) { return std::string(zone.substr(0, zone.find('/'))); }

inline std::vector<std::string> zone_regions(const std::vector<std::string>& zones) {
    std::vector<std::string> out;
    for (const std::string& zone : zones) {
        const std::string region = zone_region(zone);
        bool known = false;
        for (const std::string& one : out) {
            known = known || one == region;
        }
        if (!known) {
            out.push_back(region);
        }
    }
    return out;
}

inline std::vector<std::string> zones_of(const std::vector<std::string>& zones, std::string_view region) {
    std::vector<std::string> out;
    for (const std::string& zone : zones) {
        if (zone_region(zone) == region) {
            out.push_back(zone);
        }
    }
    return out;
}

// What is shown of a zone inside its region.
inline std::string zone_place(std::string_view zone) {
    const std::size_t at = zone.find('/');
    std::string out(at == std::string_view::npos ? zone : zone.substr(at + 1));
    for (char& c : out) {
        if (c == '_') {
            c = ' ';
        }
    }
    return out;
}

// The body of POST /api/v1/time; `parameters` is a JSON object with what changes.
inline std::string time_command(std::string_view command_id, std::string_view actor, std::string_view time, std::string_view parameters) {
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) +
           ",\"target\":\"time\",\"action\":\"time.write\",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) + ",\"parameters\":" + std::string(parameters) + "}";
}

}  // namespace synwave::hmi
