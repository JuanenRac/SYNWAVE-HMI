// =============================================================================
// SYNWAVE - core/rf_view.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the RF analyzer screens show, read from SYNWAVE-SERVER: the spectrum mask with its limit and measured curve,
// the MER, the constellation, the impulse response and the transmitter identification (GET /api/v1/analyzer/dab and
// /fm), the limits that raise alarms (GET /api/analyzer/alarms) and the parts of the report; and the bodies of the
// changes (POST /api/analyzer/alarms and /options). Everything is bounded to what the screen draws, so that a report
// takes a few kilobytes here. What the server does not report stays empty: nothing is made up.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "detail.hpp"

namespace synwave::hmi::rf {

constexpr std::size_t kCurvePoints = 256;    // of a mask curve and of the impulse response
constexpr std::size_t kConstellation = 384;  // symbols of the constellation, as the analyzer gives
constexpr float kSymbolScale = 64.0f;        // a symbol of size one, as a signed byte
constexpr std::size_t kTransmitters = 8;     // of transmitter identification shown
constexpr std::size_t kChecks = 8;
constexpr float kNoLevel = -200.0f;

// The curve measured and, under each of its points, the limit of the mask (NaN where the mask says nothing).
struct Mask {
    bool present = false;
    std::string status;  // "ok", or why there is none
    int passed = -1;     // -1 no verdict, 0 exceeded, 1 within
    std::optional<float> margin_db;
    std::optional<float> offset_hz;  // where the margin is worst
    std::vector<float> level;
    std::vector<float> limit;
    float first_hz = 0;
    float last_hz = 0;
    float floor_db = -120;  // bottom of the drawing
};

// The paths of the channel against the strongest one, from first_us to last_us.
struct Impulse {
    bool present = false;
    std::vector<float> level;
    std::vector<std::uint8_t> late;  // 1: beyond the guard interval
    float first_us = 0;
    float last_us = 0;
    float guard_us = 0;
    std::optional<float> outside_db;
};

// Differential symbols, scaled by kSymbolScale.
struct Constellation {
    std::vector<std::int8_t> i;
    std::vector<std::int8_t> q;
};

struct Transmitter {
    std::string id;  // "main:sub"; the main identifier is "?" when the analyzer cannot tell
    std::optional<float> level_db;
    std::optional<float> delay_us;
};

enum class TiiState : std::uint8_t { Absent, TooShort, Read };

struct Tii {
    TiiState state = TiiState::Absent;
    std::vector<Transmitter> list;
};

struct Report {
    std::optional<float> mer_db;
    Mask mask;
    Impulse impulse;
    Constellation constellation;
    Tii tii;
};

// One limit that raises an alarm, as the server holds it.
struct Check {
    std::string id;
    std::string code;
    std::string unit;
    std::string state;  // off, unknown, ok or exceeded
    bool enabled = false;
    std::optional<double> min;
    std::optional<double> max;
    std::string mask;                   // of the DAB mask check: critical_area or other_cases
    std::vector<std::string> expected;  // of the transmitter identification check
    std::string value;                  // what was measured, empty when nothing
    bool simulated = true;              // unless the server says it was received
};

struct Limits {
    bool loaded = false;
    std::vector<Check> checks;
};

struct Feature {
    std::string name;
    bool on = false;
};

// The parts of the report the analyzer can switch off, and the SIMULATED faults of its synthetic signal.
struct Options {
    std::vector<Feature> features;
    bool simulation = false;
    std::string fault;
    std::vector<std::string> faults;
};

// The limit of the DAB mask at this distance from the centre; NaN inside the block. `points` are (offset, dB).
inline float dab_limit(const std::vector<std::pair<float, float>>& points, float offset_hz) {
    const float offset = std::fabs(offset_hz);
    if (points.empty() || offset < points.front().first) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    for (std::size_t i = 1; i < points.size(); ++i) {
        const auto [low, above] = points[i - 1];
        const auto [high, below] = points[i];
        if (offset < high) {
            return high == low ? above : above + (below - above) * (offset - low) / (high - low);
        }
    }
    return points.back().second;
}

namespace detail {

using Kind = json::Value::Kind;

inline std::optional<float> number(const json::Value* object, std::string_view key) {
    const json::Value* value = hmi::detail::member(object, key, Kind::Number);
    if (value == nullptr || !std::isfinite(value->number) || std::fabs(value->number) > 1e9) {
        return std::nullopt;
    }
    return static_cast<float>(value->number);
}

inline float level_of(const json::Value& value) {
    return value.kind == Kind::Number && std::isfinite(value.number)
               ? static_cast<float>(std::clamp(value.number, static_cast<double>(kNoLevel), 100.0))
               : kNoLevel;
}

inline float level_of_offset(const json::Value& value) {
    return value.kind == Kind::Number && std::isfinite(value.number) ? static_cast<float>(std::clamp(value.number, -1e8, 1e8)) : 0.0f;
}

// The measured curve cut to kCurvePoints: of each stretch the point furthest above its limit (or the strongest one),
// so that what exceeds the mask is never lost. `limit_at` gives the limit of an offset, NaN where there is none.
template <typename Limit>
void curve(const json::Value* trace, Limit limit_at, Mask& out) {
    const json::Value* offsets = hmi::detail::member(trace, "offset_hz", Kind::Array);
    const json::Value* levels = hmi::detail::member(trace, "level_db", Kind::Array);
    if (offsets == nullptr || levels == nullptr || offsets->items.size() != levels->items.size() || levels->items.size() < 2) {
        return;
    }
    const std::size_t count = levels->items.size();
    const std::size_t points = std::min(count, kCurvePoints);
    for (std::size_t i = 0; i < points; ++i) {
        float best = 0;
        float best_level = kNoLevel;
        float best_limit = std::numeric_limits<float>::quiet_NaN();
        bool any = false;
        for (std::size_t at = i * count / points; at < (i + 1) * count / points; ++at) {
            const float level = level_of(levels->items[at]);
            const float limit = limit_at(level_of_offset(offsets->items[at]));
            const float excess = std::isnan(limit) ? level - 1000.0f : level - limit;
            if (!any || excess > best) {
                any = true;
                best = excess;
                best_level = level;
                best_limit = limit;
            }
        }
        out.level.push_back(best_level);
        out.limit.push_back(best_limit);
    }
    out.first_hz = level_of_offset(offsets->items.front());
    out.last_hz = level_of_offset(offsets->items.back());
}

inline Mask dab_mask(const json::Value* part, std::string_view chosen) {
    Mask out;
    const json::Value* mask = hmi::detail::member(part, "mask", Kind::Object);
    if (mask == nullptr) {
        return out;
    }
    out.present = true;
    out.status = shown_text(mask->string_at("status"), 32);
    const std::string_view name = chosen == "critical_area" ? "critical_area" : "other_cases";
    const json::Value* verdict = hmi::detail::member(hmi::detail::member(mask, "masks", Kind::Object), name, Kind::Object);
    if (const json::Value* passed = hmi::detail::member(verdict, "passed", Kind::Boolean)) {
        out.passed = passed->boolean ? 1 : 0;
    }
    out.margin_db = number(verdict, "worst_margin_db");
    out.offset_hz = number(verdict, "worst_offset_hz");
    std::vector<std::pair<float, float>> points;
    const json::Value* list = hmi::detail::member(hmi::detail::member(mask, "limits", Kind::Object), name, Kind::Array);
    if (list != nullptr) {
        for (const json::Value& point : list->items) {
            if (point.kind == Kind::Array && point.items.size() == 2 && points.size() < 16) {
                points.emplace_back(level_of_offset(point.items[0]), level_of(point.items[1]));
            }
        }
    }
    curve(hmi::detail::member(mask, "trace", Kind::Object), [&points](float hz) { return dab_limit(points, hz); }, out);
    return out;
}

// The FM mask gives steps: [from, to or null, limit] by the distance from the carrier.
inline Mask fm_mask(const json::Value* part) {
    Mask out;
    out.floor_db = -100;
    const json::Value* mask = hmi::detail::member(part, "mask", Kind::Object);
    if (mask == nullptr) {
        return out;
    }
    out.present = true;
    out.status = shown_text(mask->string_at("status"), 32);
    if (const json::Value* passed = hmi::detail::member(mask, "passed", Kind::Boolean)) {
        out.passed = passed->boolean ? 1 : 0;
    }
    out.margin_db = number(mask, "worst_margin_db");
    struct Step {
        float low, high, limit;
    };
    std::vector<Step> steps;
    if (const json::Value* list = hmi::detail::member(mask, "limits", Kind::Array)) {
        for (const json::Value& item : list->items) {
            if (item.kind == Kind::Array && item.items.size() == 3 && steps.size() < 16) {
                const float high = item.items[1].kind == Kind::Number ? level_of_offset(item.items[1]) : 1e9f;
                steps.push_back({level_of_offset(item.items[0]), high, level_of(item.items[2])});
            }
        }
    }
    curve(hmi::detail::member(mask, "trace", Kind::Object), [&steps](float hz) {
        for (const Step& step : steps) {
            if (std::fabs(hz) > step.low && std::fabs(hz) <= step.high) {
                return step.limit;
            }
        }
        return std::numeric_limits<float>::quiet_NaN();
    }, out);
    return out;
}

inline Impulse impulse(const json::Value* part) {
    Impulse out;
    const json::Value* object = hmi::detail::member(part, "impulse_response", Kind::Object);
    const json::Value* levels = hmi::detail::member(object, "level_db", Kind::Array);
    const auto step = number(object, "step_us");
    const auto first = number(object, "first_us");
    const auto guard = number(object, "guard_us");
    if (levels == nullptr || levels->items.size() < 2 || levels->items.size() > 8192 || !step || !first || !guard || !(*step > 0)) {
        return out;
    }
    out.present = true;
    out.first_us = *first;
    out.last_us = *first + *step * static_cast<float>(levels->items.size() - 1);
    out.guard_us = *guard;
    out.outside_db = number(object, "outside_guard_db");
    const std::size_t count = levels->items.size();
    const std::size_t points = std::min(count, kCurvePoints);
    for (std::size_t i = 0; i < points; ++i) {
        float strongest = kNoLevel;
        std::size_t where = i * count / points;
        for (std::size_t at = where; at < (i + 1) * count / points; ++at) {
            const float level = level_of(levels->items[at]);
            if (level > strongest) {
                strongest = level;
                where = at;
            }
        }
        out.level.push_back(strongest);
        out.late.push_back(*first + *step * static_cast<float>(where) > *guard ? 1 : 0);
    }
    return out;
}

inline Constellation constellation(const json::Value* part) {
    Constellation out;
    const json::Value* object = hmi::detail::member(part, "constellation", Kind::Object);
    const json::Value* i = hmi::detail::member(object, "i", Kind::Array);
    const json::Value* q = hmi::detail::member(object, "q", Kind::Array);
    if (i == nullptr || q == nullptr || i->items.size() != q->items.size()) {
        return out;
    }
    const auto byte = [](const json::Value& value) {
        const double size = value.kind == Kind::Number && std::isfinite(value.number) ? value.number : 0.0;
        return static_cast<std::int8_t>(std::lround(std::clamp(size * kSymbolScale, -127.0, 127.0)));
    };
    for (std::size_t at = 0; at < std::min(i->items.size(), kConstellation); ++at) {
        out.i.push_back(byte(i->items[at]));
        out.q.push_back(byte(q->items[at]));
    }
    return out;
}

inline std::string whole(const json::Value* value) {
    if (value == nullptr || value->kind != Kind::Number || !(value->number >= 0 && value->number < 1000)) {
        return "?";
    }
    return std::to_string(static_cast<int>(value->number));
}

inline Tii tii(const json::Value* part) {
    Tii out;
    const json::Value* object = hmi::detail::member(part, "tii", Kind::Object);
    if (object == nullptr) {
        return out;
    }
    const json::Value* list = hmi::detail::member(object, "transmitters", Kind::Array);
    if (list == nullptr) {
        out.state = TiiState::TooShort;
        return out;
    }
    out.state = TiiState::Read;
    for (const json::Value& item : list->items) {
        if (item.kind == Kind::Object && out.list.size() < kTransmitters) {
            out.list.push_back({whole(item.find("main_id")) + ":" + whole(item.find("sub_id")), number(&item, "level_db"),
                                number(&item, "delay_us")});
        }
    }
    return out;
}

// A short word of the server that may go into a request: lower case letters, digits and "_".
inline bool word(std::string_view text) {
    return !text.empty() && text.size() <= 32 && text.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string_view::npos;
}

// "main:sub" of a transmitter whose identifiers are known.
inline bool transmitter_id(std::string_view text) {
    const std::size_t colon = text.find(':');
    return colon != std::string_view::npos && colon > 0 && colon <= 2 && text.size() - colon - 1 > 0 && text.size() - colon - 1 <= 2 &&
           text.find_first_not_of("0123456789:") == std::string_view::npos && text.find(':', colon + 1) == std::string_view::npos;
}

}  // namespace detail

// The "dab" or "fm" object of a reading; `chosen` is the DAB mask of the alarm.
inline Report parse_report(const json::Value* part, bool dab, std::string_view chosen) {
    Report out;
    out.mer_db = detail::number(part, "mer_db");
    if (dab) {
        out.mask = detail::dab_mask(part, chosen);
        out.impulse = detail::impulse(part);
        out.constellation = detail::constellation(part);
        out.tii = detail::tii(part);
    } else {
        out.mask = detail::fm_mask(part);
    }
    return out;
}

// GET /api/analyzer/alarms.
inline Limits parse_limits(std::string_view body) {
    using Kind = json::Value::Kind;
    Limits out;
    const auto doc = json::parse(body);
    const json::Value* list = hmi::detail::member(hmi::detail::data_of(doc), "checks", Kind::Array);
    if (list == nullptr) {
        return out;
    }
    out.loaded = true;
    for (const json::Value& item : list->items) {
        const json::Value* settings = hmi::detail::member(&item, "settings", Kind::Object);
        Check check;
        check.id = shown_text(item.string_at("id"), 32);
        if (settings == nullptr || !detail::word(check.id) || out.checks.size() >= kChecks) {
            continue;
        }
        check.code = shown_text(item.string_at("code"), 48);
        check.unit = shown_text(item.string_at("unit"), 8);
        check.state = shown_text(item.string_at("state"), 16);
        check.enabled = hmi::detail::flag_of(settings, "enabled") == Flag::Yes;
        for (const char* key : {"min_db", "min_hz"}) {
            if (const json::Value* value = hmi::detail::member(settings, key, Kind::Number)) {
                check.min = value->number;
            }
        }
        for (const char* key : {"max_db", "max_hz"}) {
            if (const json::Value* value = hmi::detail::member(settings, key, Kind::Number)) {
                check.max = value->number;
            }
        }
        check.mask = shown_text(settings->string_at("mask"), 24);
        if (const json::Value* expected = hmi::detail::member(settings, "expected", Kind::Array)) {
            for (const json::Value& id : expected->items) {
                if (id.kind == Kind::String && detail::transmitter_id(id.text) && check.expected.size() < 16) {
                    check.expected.push_back(id.text);
                }
            }
        }
        if (const json::Value* value = item.find("value")) {
            if (value->kind == Kind::Number && std::isfinite(value->number)) {
                char text[32];
                std::snprintf(text, sizeof text, "%.*f", check.unit == "dB" ? 1 : 0, value->number);
                check.value = text;
            } else if (value->kind == Kind::Array) {
                for (const json::Value& id : value->items) {
                    if (id.kind == Kind::String && check.value.size() < 120) {
                        check.value += (check.value.empty() ? "" : "  ") + shown_text(id.text, 8);
                    }
                }
            }
        }
        check.simulated = hmi::detail::flag_of(&item, "simulated") != Flag::No;
        out.checks.push_back(std::move(check));
    }
    return out;
}

// `reading` of GET /api/v1/analyzer: its "options".
inline Options parse_options(const json::Value* reading) {
    using Kind = json::Value::Kind;
    Options out;
    const json::Value* options = hmi::detail::member(reading, "options", Kind::Object);
    if (const json::Value* features = hmi::detail::member(options, "features", Kind::Object)) {
        for (const auto& [name, on] : features->members) {
            if (on.kind == Kind::Boolean && detail::word(name) && out.features.size() < 8) {
                out.features.push_back({name, on.boolean});
            }
        }
    }
    const json::Value* simulation = hmi::detail::member(options, "simulation", Kind::Object);
    out.simulation = hmi::detail::flag_of(simulation, "available") == Flag::Yes;
    if (out.simulation) {
        out.fault = shown_text(simulation->string_at("fault"), 32);
        if (const json::Value* faults = hmi::detail::member(simulation, "faults", Kind::Array)) {
            for (const json::Value& fault : faults->items) {
                if (fault.kind == Kind::String && detail::word(fault.text) && out.faults.size() < 10) {
                    out.faults.push_back(fault.text);
                }
            }
        }
    }
    return out;
}

// The routes of the changes.
inline constexpr const char* kAlarmsPath = "/api/analyzer/alarms";
inline constexpr const char* kOptionsPath = "/api/analyzer/options";

inline std::string check_body(const std::string& id, const std::string& key, const std::string& literal) {
    if (!detail::word(id) || !detail::word(key)) {
        return {};
    }
    return "{\"checks\":{\"" + id + "\":{\"" + key + "\":" + literal + "}}}";
}

inline std::string enable_body(const std::string& id, bool on) { return check_body(id, "enabled", on ? "true" : "false"); }

inline std::string number_body(const std::string& id, const std::string& key, double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.0f", value);
    return check_body(id, key, text);
}

inline std::string mask_body(const std::string& mask) {
    return mask == "critical_area" || mask == "other_cases" ? check_body("dab_mask", "mask", "\"" + mask + "\"") : std::string();
}

// The expected transmitters: those received now whose identifiers are known; empty when there is none.
inline std::string expected_body(const std::vector<Transmitter>& found) {
    std::string list;
    for (const Transmitter& item : found) {
        if (detail::transmitter_id(item.id)) {
            list += (list.empty() ? "[\"" : ",\"") + item.id + "\"";
        }
    }
    return list.empty() ? list : check_body("tii", "expected", list + "]");
}

inline std::string feature_body(const std::string& name, bool on) {
    return detail::word(name) ? "{\"features\":{\"" + name + "\":" + (on ? "true" : "false") + "}}" : std::string();
}

inline std::string fault_body(const std::string& fault) {
    return detail::word(fault) ? "{\"simulation_fault\":\"" + fault + "\"}" : std::string();
}

// The next value of a numeric limit: a step up or down, inside what the server takes, the lower limit of the pilot
// never above the upper one.
inline double stepped(const Check& check, bool lower, int direction) {
    struct Range {
        const char* id;
        double from, to, step;
    };
    static constexpr Range kRanges[] = {{"mer", 0, 60, 1},        {"echo", -50, 0, 1},           {"deviation", 10000, 150000, 1000},
                                        {"pilot", 0, 20000, 250}, {"frequency", 10, 100000, 100}};
    const std::optional<double>& now = lower ? check.min : check.max;
    for (const Range& range : kRanges) {
        if (check.id == range.id && now) {
            double next = std::clamp(*now + direction * range.step, range.from, range.to);
            if (check.min && check.max) {
                next = lower ? std::min(next, *check.max) : std::max(next, *check.min);
            }
            return next;
        }
    }
    return now.value_or(0);
}

}  // namespace synwave::hmi::rf
