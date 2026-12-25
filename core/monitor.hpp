// =============================================================================
// SYNWAVE - core/monitor.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What SYNWAVE-SERVER keeps besides the live state, shown only: the history of a quantity (GET /api/v1/history), the
// RF analyzer (/api/v1/analyzer and its parts) and what to notice about the programme and RDS (/api/v1/programme,
// /programme/preview and /rds). What the server does not report stays empty, and the pages say so: nothing is made up.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "detail.hpp"
#include "rf_view.hpp"
#include "wave.hpp"

namespace synwave::hmi {

// The quantities of the first page, and of the charts.
constexpr const char* kMainQuantities[] = {"pa.forward_power",      "pa.reflected_power", "pa.vswr",
                                           "pa.module_temperature", "supply.total_power", "frequency.carrier"};
constexpr std::size_t kMainCount = sizeof kMainQuantities / sizeof kMainQuantities[0];

constexpr std::uint32_t kHistorySpans[] = {3600, 24 * 3600, 7 * 24 * 3600};  // seconds: 1 h, 24 h, 7 d
constexpr const char* kHistorySpanNames[] = {"1 h", "24 h", "7 d"};
constexpr std::size_t kHistoryPoints = 240;  // the server gathers more lines than this into equal spans

// "2030-01-02T03:04:05..." less `seconds`, as the server reads a time; empty when the time is not understood.
inline std::string utc_minus(std::string_view utc, std::uint32_t seconds) {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    const std::string text(utc.substr(0, 19));
    if (std::sscanf(text.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &year, &month, &day, &hour, &minute, &second) != 6 || year < 1970 ||
        year > 9999 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 60) {
        return {};
    }
    // days since 1970-01-01 and back (proleptic Gregorian calendar)
    const long long y = month <= 2 ? year - 1 : year;
    const long long era = y / 400;
    const long long of_era = y - era * 400;
    const long long of_year = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    const long long days = era * 146097 + of_era * 365 + of_era / 4 - of_era / 100 + of_year - 719468;
    long long at = days * 86400 + hour * 3600 + minute * 60 + second - static_cast<long long>(seconds);
    if (at < 0) {
        return {};
    }
    const long long z = at / 86400 + 719468;
    const long long rest = at % 86400;
    const long long back_era = z / 146097;
    const long long doe = z - back_era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    const int d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    const int m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    const int yr = static_cast<int>(yoe + back_era * 400 + (m <= 2 ? 1 : 0));
    char out[80];
    std::snprintf(out, sizeof out, "%04d-%02d-%02dT%02d:%02d:%02dZ", yr, m, d, static_cast<int>(rest / 3600),
                  static_cast<int>(rest / 60 % 60), static_cast<int>(rest % 60));
    return out;
}

// What to ask for the chart. Empty metric: nothing.
struct HistoryAsk {
    std::string metric;
    std::string instance;
    std::uint32_t span_s = kHistorySpans[0];
    bool operator==(const HistoryAsk& o) const { return metric == o.metric && instance == o.instance && span_s == o.span_s; }
    bool operator!=(const HistoryAsk& o) const { return !(*this == o); }
};

// The path of the request, ending at the time of the server; empty when it cannot be asked.
inline std::string history_path(const HistoryAsk& ask, std::string_view server_time) {
    const std::string from = utc_minus(server_time, ask.span_s);
    const auto word = [](std::string_view text) {
        return !text.empty() && text.size() <= 64 && text.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_.") == std::string_view::npos;
    };
    if (from.empty() || !word(ask.metric) || (!ask.instance.empty() && !word(ask.instance))) {
        return {};
    }
    return "/api/v1/history?metric_id=" + ask.metric + (ask.instance.empty() ? "" : "&instance=" + ask.instance) + "&from=" + from +
           "&limit=" + std::to_string(kHistoryPoints);
}

struct HistoryView {
    bool loaded = false;  // the server answered for what was asked
    HistoryAsk of;
    std::string unit;
    bool simulated = false;   // any origin but HARDWARE
    bool thinned = false;     // each point gathers several readings
    std::vector<float> values;  // NaN: no value at that time
    double low = 0;             // of everything read, the gathered ones included
    double high = 0;
    bool any = false;  // at least one value
    std::string from;
    std::string to;
};

inline HistoryView parse_history(std::string_view body, const HistoryAsk& asked) {
    using Kind = json::Value::Kind;
    HistoryView out;
    out.of = asked;
    const auto doc = json::parse(body);
    const json::Value* data = detail::data_of(doc);
    const json::Value* points = detail::member(data, "points", Kind::Array);
    // an answer about something else is not the answer to this question
    if (points == nullptr || data->string_at("metric_id") != asked.metric || data->string_at("instance") != asked.instance) {
        return out;
    }
    out.loaded = true;
    out.unit = shown_text(data->string_at("unit"), 16);
    out.simulated = data->string_at("origin") != "HARDWARE";
    out.thinned = detail::flag_of(data, "thinned") == Flag::Yes;
    out.from = shown_time(data->string_at("from"));
    out.to = shown_time(data->string_at("to"));
    for (const json::Value& point : points->items) {
        if (out.values.size() >= kHistoryPoints) {
            break;
        }
        const json::Value* value = detail::member(&point, "value", Kind::Number);
        if (value == nullptr || !std::isfinite(value->number)) {
            out.values.push_back(std::numeric_limits<float>::quiet_NaN());
            continue;
        }
        const json::Value* low = detail::member(&point, "min", Kind::Number);
        const json::Value* high = detail::member(&point, "max", Kind::Number);
        const double bottom = low != nullptr ? low->number : value->number;
        const double top = high != nullptr ? high->number : value->number;
        out.low = out.any ? std::min(out.low, bottom) : bottom;
        out.high = out.any ? std::max(out.high, top) : top;
        out.any = true;
        out.values.push_back(static_cast<float>(value->number));
    }
    return out;
}

constexpr std::size_t kWaterfallRows = 60;    // the analyzer keeps as many
constexpr std::size_t kWaterfallCols = 256;   // of each row, the strongest of each stretch
constexpr float kWaterfallFloor = -110.0f;    // dBFS drawn as the background
constexpr float kWaterfallCeiling = -10.0f;   // dBFS and above drawn brightest

// The spectra of the latest blocks of the analyzer, newest first, as strengths from 0 to 255.
struct Waterfall {
    long long sequence = -1;  // of the newest block
    std::size_t rows = 0;
    std::size_t cols = 0;
    bool simulated = false;  // any row of it
    bool too_large = false;  // the server answered more than the screen can take
    std::vector<std::uint8_t> cells;  // rows * cols
};

// Where the receiver of the analyzer listens, as the analyzer says it. Reception only: nothing here reaches the transmitter.
struct Tuning {
    bool known = false;    // the analyzer says the three figures
    bool tunable = false;  // not a recording
    double frequency_hz = 0;
    double sample_rate_hz = 0;
    double gain_db = 0;
    std::vector<double> spans_hz;  // the widths it offers
};

constexpr double kLowestTuneHz = 24e6;
constexpr double kHighestTuneHz = 1766e6;
constexpr double kHighestGainDb = 50;

// The blocks of DAB band III, in kHz.
struct DabBlock {
    const char* name;
    int khz;
};
inline constexpr DabBlock kDabBlocks[] = {
    {"5A", 174928},  {"5B", 176640},  {"5C", 178352},  {"5D", 180064},  {"6A", 181936},  {"6B", 183648},  {"6C", 185360},
    {"6D", 187072},  {"7A", 188928},  {"7B", 190640},  {"7C", 192352},  {"7D", 194064},  {"8A", 195936},  {"8B", 197648},
    {"8C", 199360},  {"8D", 201072},  {"9A", 202928},  {"9B", 204640},  {"9C", 206352},  {"9D", 208064},  {"10A", 209936},
    {"10B", 211648}, {"10C", 213360}, {"10D", 215072}, {"11A", 216928}, {"11B", 218640}, {"11C", 220352}, {"11D", 222064},
    {"12A", 223936}, {"12B", 225648}, {"12C", 227360}, {"12D", 229072}, {"13A", 230784}, {"13B", 232496}, {"13C", 234208},
    {"13D", 235776}, {"13E", 237488}, {"13F", 239200}};

// A step of the frequency, to the kHz and inside what a receiver takes.
inline double tune_step(double hz, double delta_hz) {
    return std::min(kHighestTuneHz, std::max(kLowestTuneHz, std::round((hz + delta_hz) / 1000.0) * 1000.0));
}

// The block above (up) or below this frequency; at an end of the band, the block of that end.
inline const DabBlock& dab_block_beside(double hz, bool up) {
    constexpr std::size_t count = sizeof kDabBlocks / sizeof kDabBlocks[0];
    if (up) {
        for (const DabBlock& block : kDabBlocks) {
            if (block.khz * 1000.0 > hz + 500) {
                return block;
            }
        }
        return kDabBlocks[count - 1];
    }
    for (std::size_t i = count; i > 0; --i) {
        if (kDabBlocks[i - 1].khz * 1000.0 < hz - 500) {
            return kDabBlocks[i - 1];
        }
    }
    return kDabBlocks[0];
}

// The order: only what was changed, in whole Hz. Empty when nothing was.
inline std::string tuning_body(std::optional<double> frequency_hz, std::optional<double> sample_rate_hz,
                               std::optional<double> gain_db) {
    std::string out;
    const auto add = [&out](const char* key, const char* format, double value) {
        char text[64];
        std::snprintf(text, sizeof text, format, value);
        out += (out.empty() ? "{\"" : ",\"") + std::string(key) + "\":" + text;
    };
    if (frequency_hz) {
        add("frequency_hz", "%.0f", *frequency_hz);
    }
    if (sample_rate_hz) {
        add("sample_rate_hz", "%.0f", *sample_rate_hz);
    }
    if (gain_db) {
        add("gain_db", "%.1f", *gain_db);
    }
    return out.empty() ? out : out + "}";
}

struct AnalyzerView {
    Tuning tuning;
    bool loaded = false;  // the server answered
    bool dab = false;
    bool enabled = false;
    std::string link;  // of the server with the analyzer: off, waiting, ok, unreachable, refused or invalid
    bool has_reading = false;
    bool stale = false;
    bool simulated = true;  // unless the analyzer says it received it
    std::string status;     // of the figures: ok, or why there are none
    std::vector<WaveCard> cards;
    std::vector<float> spectrum;  // dBFS, relative and not calibrated
    std::string span;             // "-200 ... 200 kHz"
    long long sequence = -1;      // of the block measured, to ask for the waterfall only when it is new
    Waterfall waterfall;
    rf::Report report;    // mask, constellation, impulse response and transmitter identification
    rf::Limits limits;    // the limits that raise alarms
    rf::Options options;  // the parts of the report and the simulated faults
};

namespace detail {

// A number of the analyzer with its unit, or a dash.
inline std::string figure(const json::Value* object, std::string_view key, const char* unit, int decimals = 0) {
    const json::Value* value = member(object, key, json::Value::Kind::Number);
    if (value == nullptr || !std::isfinite(value->number)) {
        return "-";
    }
    char text[48];
    std::snprintf(text, sizeof text, "%.*f%s%s", decimals, value->number, *unit == '\0' ? "" : " ", unit);
    return text;
}

inline std::string said(const json::Value* object, std::string_view key) {
    const json::Value* value = member(object, key, json::Value::Kind::String);
    return value == nullptr ? std::string("-") : shown_text(value->text, 64);
}

inline WaveLine yes_or_dash(Text name, const json::Value* object, std::string_view key, bool warn_when) {
    const Flag flag = flag_of(object, key);
    if (flag == Flag::Unread) {
        return {name, "-"};
    }
    return {name, {}, true, flag == Flag::Yes, (flag == Flag::Yes) == warn_when};
}

}  // namespace detail

// `summary` is the answer of /api/v1/analyzer, `spectrum` of /analyzer/spectrum, `figures` of /analyzer/fm or /dab and
// `alarms` of /api/analyzer/alarms.
inline AnalyzerView parse_analyzer(std::string_view summary, std::string_view spectrum, std::string_view figures, bool dab,
                                   std::string_view alarms = {}) {
    using Kind = json::Value::Kind;
    AnalyzerView out;
    out.dab = dab;
    const auto doc = json::parse(summary);
    const json::Value* data = detail::data_of(doc);
    if (data == nullptr || detail::member(data, "enabled", Kind::Boolean) == nullptr) {
        return out;
    }
    out.loaded = true;
    out.enabled = detail::flag_of(data, "enabled") == Flag::Yes;
    out.link = shown_text(data->string_at("link"), 16);
    out.limits = rf::parse_limits(alarms);
    out.options = rf::parse_options(detail::member(data, "reading", Kind::Object));
    if (const json::Value* tuning = detail::member(detail::member(data, "reading", Kind::Object), "tuning", Kind::Object)) {
        const json::Value* hz = detail::member(tuning, "frequency_hz", Kind::Number);
        const json::Value* span = detail::member(tuning, "sample_rate_hz", Kind::Number);
        const json::Value* gain = detail::member(tuning, "gain_db", Kind::Number);
        if (hz != nullptr && span != nullptr && gain != nullptr && std::isfinite(hz->number) && std::isfinite(span->number) &&
            std::isfinite(gain->number)) {
            out.tuning.known = true;
            out.tuning.tunable = detail::flag_of(tuning, "tunable") == Flag::Yes;
            out.tuning.frequency_hz = hz->number;
            out.tuning.sample_rate_hz = span->number;
            out.tuning.gain_db = gain->number;
            if (const json::Value* spans = detail::member(tuning, "spans_hz", Kind::Array)) {
                for (const json::Value& item : spans->items) {
                    if (item.kind == Kind::Number && std::isfinite(item.number) && item.number > 0 && out.tuning.spans_hz.size() < 6) {
                        out.tuning.spans_hz.push_back(item.number);
                    }
                }
            }
        }
    }
    const auto part_doc = json::parse(figures);
    const json::Value* reading = detail::member(detail::data_of(part_doc), "reading", Kind::Object);
    if (!out.enabled || out.link != "ok" || reading == nullptr) {
        return out;
    }
    out.has_reading = true;
    out.stale = detail::flag_of(reading, "stale") == Flag::Yes;
    if (const json::Value* sequence = detail::member(reading, "sequence", Kind::Number);
        sequence != nullptr && sequence->number >= 0 && sequence->number < 1e15) {
        out.sequence = static_cast<long long>(sequence->number);
    }
    out.simulated = detail::flag_of(reading, "simulated") != Flag::No;
    const json::Value* part = detail::member(reading, dab ? "dab" : "fm", Kind::Object);
    out.status = part == nullptr ? std::string() : shown_text(part->string_at("status"), 32);
    if (out.status == "ok") {
        // the mask of the alarm, or the one the server names in the summary
        std::string chosen = shown_text(detail::member(data, "mask", Kind::Object) != nullptr ? detail::member(data, "mask", Kind::Object)->string_at("limits") : std::string_view(), 24);
        for (const rf::Check& check : out.limits.checks) {
            if (check.id == "dab_mask" && !check.mask.empty()) {
                chosen = check.mask;
            }
        }
        out.report = rf::parse_report(part, dab, chosen);
        if (dab) {
            out.cards.push_back({Text::an_figures, "", {
                {Text::an_mer, detail::figure(part, "mer_db", "dB", 1)},
                {Text::an_offset, detail::figure(detail::member(part, "sync", Kind::Object), "frequency_offset_hz", "Hz")},
                {Text::an_bandwidth, detail::figure(detail::member(part, "occupancy", Kind::Object), "occupied_bandwidth_hz", "Hz")}}});
        } else {
            const json::Value* rds = detail::member(part, "rds", Kind::Object);
            out.cards.push_back({Text::an_figures, "", {
                {Text::an_offset, detail::figure(part, "carrier_offset_hz", "Hz")},
                {Text::an_deviation, detail::figure(part, "peak_deviation_hz", "Hz")},
                detail::yes_or_dash(Text::an_over, part, "over_deviation", true),
                {Text::an_pilot, detail::figure(part, "pilot_deviation_hz", "Hz")},
                {Text::an_mpx, detail::figure(part, "mpx_power_dbr", "dBr", 1)}}});
            out.cards.push_back({Text::nav_rds, "", {{Text::an_pi, detail::said(rds, "pi")}, {Text::an_ps, detail::said(rds, "ps")}}});
        }
    }
    if (dab) {
        const json::Value* mask = detail::member(data, "mask", Kind::Object);
        WaveCard card{Text::an_mask, "", {}};
        card.lines.push_back(detail::yes_or_dash(Text::an_mask_over, mask, "exceeded", true));
        card.lines.push_back({Text::an_margin, detail::figure(mask, "worst_margin_db", "dB", 1)});
        card.lines.push_back({Text::an_offset, detail::figure(mask, "worst_offset_hz", "Hz")});
        out.cards.push_back(std::move(card));
    }
    const auto spectrum_doc = json::parse(spectrum);
    const json::Value* trace = detail::member(detail::member(detail::data_of(spectrum_doc), "reading", Kind::Object), "spectrum", Kind::Object);
    const json::Value* levels = detail::member(trace, "levels", Kind::Array);
    const json::Value* first = detail::member(trace, "first_offset_hz", Kind::Number);
    const json::Value* bin = detail::member(trace, "bin_hz", Kind::Number);
    if (levels != nullptr && levels->items.size() > 1) {
        // at most kMaxPoints: each one is the strongest of its stretch
        const std::size_t count = levels->items.size();
        const std::size_t points = std::min<std::size_t>(count, kMaxPoints);
        for (std::size_t i = 0; i < points; ++i) {
            float strongest = -120.0f;
            for (std::size_t at = i * count / points; at < (i + 1) * count / points; ++at) {
                const json::Value& level = levels->items[at];
                if (level.kind == Kind::Number && std::isfinite(level.number)) {
                    strongest = std::max(strongest, static_cast<float>(std::min(0.0, level.number)));
                }
            }
            out.spectrum.push_back(strongest);
        }
        if (first != nullptr && bin != nullptr && std::fabs(first->number) < 1e9 && std::fabs(bin->number) < 1e7) {
            char text[64];
            std::snprintf(text, sizeof text, "%.0f ... %.0f kHz", first->number / 1000,
                          (first->number + bin->number * static_cast<double>(count - 1)) / 1000);
            out.span = text;
        }
    }
    return out;
}

namespace detail {

// The answer with every array "levels" emptied and its numbers in `rows`: a waterfall holds tens of thousands of them,
// too many to keep each as a value of the reader. False when one of the arrays cannot be read; `too_large` when there
// are more of them, or longer ones, than the screen takes.
inline bool take_levels(std::string_view body, std::string& rest, std::vector<std::vector<float>>& rows, bool& too_large) {
    constexpr std::size_t kMostRows = 512;
    constexpr std::size_t kMostLevels = 16384;
    constexpr std::string_view kKey = "\"levels\"";
    bool quoted = false;
    std::size_t at = 0;
    const auto skip = [&body](std::size_t from) {
        while (from < body.size() && (body[from] == ' ' || body[from] == '\n' || body[from] == '\r' || body[from] == '\t')) {
            ++from;
        }
        return from;
    };
    while (at < body.size()) {
        const char c = body[at];
        if (!quoted && c == '"' && body.substr(at, kKey.size()) == kKey) {
            std::size_t next = skip(at + kKey.size());
            if (next < body.size() && body[next] == ':') {
                next = skip(next + 1);
                const std::size_t end = next < body.size() && body[next] == '[' ? body.find(']', next) : std::string_view::npos;
                too_large = rows.size() >= kMostRows;
                if (end == std::string_view::npos || too_large) {
                    return false;
                }
                std::vector<float> levels;
                for (std::size_t from = skip(next + 1); from < end;) {
                    std::size_t to = body.find(',', from);
                    to = to == std::string_view::npos || to > end ? end : to;
                    char text[32];
                    too_large = levels.size() >= kMostLevels;
                    if (to - from >= sizeof text || too_large) {
                        return false;
                    }
                    body.copy(text, to - from, from);
                    text[to - from] = '\0';
                    char* stop = nullptr;
                    const float value = std::strtof(text, &stop);
                    // null: a bin without a level, drawn as the floor
                    levels.push_back(stop != text && std::isfinite(value) ? value : -200.0f);
                    from = skip(to + 1);
                }
                rows.push_back(std::move(levels));
                rest += "\"levels\":[]";
                at = end + 1;
                continue;
            }
        }
        if (c == '"') {
            quoted = !quoted;
        } else if (quoted && c == '\\' && at + 1 < body.size()) {
            rest += c;
            ++at;
        }
        rest += body[at++];
    }
    return true;
}

}  // namespace detail

// The answer of /api/v1/analyzer/waterfall. Rows of another tuning or size than the newest one are left out.
inline Waterfall parse_waterfall(std::string_view body) {
    using Kind = json::Value::Kind;
    Waterfall out;
    std::string rest;
    std::vector<std::vector<float>> levels;
    if (!detail::take_levels(body, rest, levels, out.too_large)) {
        return out;
    }
    const auto doc = json::parse(rest);
    const json::Value* reading = detail::member(detail::data_of(doc), "reading", Kind::Object);
    const json::Value* list = detail::member(reading, "rows", Kind::Array);
    if (list == nullptr || list->items.empty() || list->items.size() != levels.size() || levels.back().empty()) {
        return out;
    }
    const std::size_t width = levels.back().size();
    const json::Value* center = detail::member(&list->items.back(), "center_hz", Kind::Number);
    out.cols = std::min(width, kWaterfallCols);
    for (std::size_t i = list->items.size(); i-- > 0 && out.rows < kWaterfallRows;) {
        const json::Value* own = detail::member(&list->items[i], "center_hz", Kind::Number);
        if (levels[i].size() != width || (own == nullptr) != (center == nullptr) || (own != nullptr && own->number != center->number)) {
            break;  // older than the last change of tuning
        }
        out.simulated = out.simulated || detail::flag_of(&list->items[i], "simulated") != Flag::No;
        for (std::size_t col = 0; col < out.cols; ++col) {
            float strongest = -200.0f;
            for (std::size_t at = col * width / out.cols; at < (col + 1) * width / out.cols; ++at) {
                strongest = std::max(strongest, levels[i][at]);
            }
            const float part = (std::clamp(strongest, kWaterfallFloor, kWaterfallCeiling) - kWaterfallFloor) /
                               (kWaterfallCeiling - kWaterfallFloor);
            out.cells.push_back(static_cast<std::uint8_t>(part * 255.0f + 0.5f));
        }
        ++out.rows;
    }
    const json::Value* sequence = detail::member(&list->items.back(), "sequence", Kind::Number);
    if (sequence != nullptr && sequence->number >= 0 && sequence->number < 1e15) {
        out.sequence = static_cast<long long>(sequence->number);
    }
    return out;
}

// The output level as the server holds it (GET /api/power/timetable). Only shown: the timetable and the ceiling are
// set in Studio.
struct PowerView {
    bool valid = false;
    std::string level;       // in force, "-3 dB"
    std::string configured;  // the one set
    std::string target;      // empty: none
    std::string ceiling;     // empty: none
    Text reason = Text::count;  // why; count: not said
    bool ramping = false;
    bool timetable_on = false;
    bool simulated = false;
    std::string clock;  // "time  zone" of a server clock that says it is not synchronised
};

inline PowerView parse_power(std::string_view body) {
    using Kind = json::Value::Kind;
    PowerView out;
    const auto doc = json::parse(body);
    const json::Value* data = detail::data_of(doc);
    if (data == nullptr) {
        return out;
    }
    const auto db = [data](std::string_view name) {
        const json::Value* v = data->find(name);
        if (v == nullptr || v->kind != json::Value::Kind::Number || !(v->number >= -200 && v->number <= 100)) {
            return std::string();
        }
        char text[24];
        std::snprintf(text, sizeof text, "%.1f dB", v->number);
        return std::string(text);
    };
    out.level = db("level_db");
    if (out.level.empty()) {
        return out;
    }
    out.valid = true;
    out.configured = db("configured_level_db");
    out.target = db("target_level_db");
    out.ceiling = db("max_level_db");
    const std::string why = shown_text(data->string_at("reason"), 16);
    out.reason = why == "off"        ? Text::pw_off
                 : why == "override" ? Text::nt_by_override
                 : why == "date"     ? Text::nt_by_date
                 : why == "week"     ? Text::nt_by_week
                 : why == "default"  ? Text::nt_by_default
                 : why == "clock"    ? Text::pw_held_clock
                                     : Text::count;
    out.ramping = detail::flag_of(data, "ramping") == Flag::Yes;
    out.simulated = detail::flag_of(data, "simulated") == Flag::Yes;
    out.timetable_on = detail::flag_of(detail::member(data, "timetable", Kind::Object), "enabled") == Flag::Yes;
    const json::Value* clock = detail::member(data, "clock", Kind::Object);
    if (clock != nullptr && detail::flag_of(clock, "synchronised") == Flag::No) {
        out.clock = shown_text(clock->string_at("local"), 32) + "  " + shown_text(clock->string_at("time_zone"), 40);
    }
    return out;
}

// What to notice about the programme and RDS, each part only when the server said it.
struct Notices {
    bool programme = false;  // the timetable was read
    bool rds = false;        // the RDS was read
    std::string override_by;     // empty: nothing is forced
    std::string override_until;  // empty: until somebody releases it
    std::string next_change;     // local time of the next change of the programme
    std::vector<std::string> skipped;  // "name  time" of entries the clock skips
    std::vector<std::string> traffic;  // "who  until"
    std::vector<std::string> altered;  // what of the RDS on air differs from what is set
    bool encoder_connected = false;
    std::string preset;                    // RDS preset on air; empty: the settings themselves
    Text preset_reason = Text::count;      // why it is on air; count: not said
    std::vector<std::string> scheduled;    // "ps", "radiotext" taken from the timetable
    std::vector<std::string> sourced;      // the same, taken from a data source
    std::vector<std::string> unsupported;  // what of the RDS settings this server does not do
    std::string clock;                     // "time  zone" of a server clock that says it is not synchronised
};

inline Notices parse_notices(std::string_view programme, std::string_view preview, std::string_view rds) {
    using Kind = json::Value::Kind;
    static constexpr std::size_t kMaxRows = 5;
    Notices out;
    const auto programme_doc = json::parse(programme);
    if (const json::Value* data = detail::data_of(programme_doc)) {
        out.programme = true;
        if (const json::Value* forced = detail::member(data, "override", Kind::Object)) {
            out.override_by = shown_text(forced->string_at("actor"), 32);
            if (out.override_by.empty()) {
                out.override_by = "-";
            }
            out.override_until = shown_time(forced->string_at("until"));
        }
        if (const json::Value* next = detail::member(data, "next", Kind::Object)) {
            out.next_change = shown_text(next->string_at("local"), 32);
        }
    }
    const auto preview_doc = json::parse(preview);
    if (const json::Value* list = detail::member(detail::data_of(preview_doc), "skipped", Kind::Array)) {
        for (const json::Value& item : list->items) {
            if (out.skipped.size() < kMaxRows) {
                out.skipped.push_back(shown_text(item.string_at("name"), 48) + "  " + shown_time(item.string_at("at_utc")));
            }
        }
    }
    const auto rds_doc = json::parse(rds);
    if (const json::Value* data = detail::data_of(rds_doc)) {
        out.rds = true;
        out.encoder_connected = detail::flag_of(data, "encoder_connected") == Flag::Yes;
        if (const json::Value* list = detail::member(data, "announcements", Kind::Array)) {
            for (const json::Value& item : list->items) {
                if (out.traffic.size() < kMaxRows) {
                    const std::string station = shown_text(item.string_at("station"), 8);
                    out.traffic.push_back((station.empty() ? "" : station + "  ") + shown_text(item.string_at("actor"), 32) + "  " +
                                          shown_time(item.string_at("until")));
                }
            }
        }
        const json::Value* effective = detail::member(data, "effective", Kind::Object);
        const auto words = [](const json::Value* list, std::vector<std::string>& into) {
            if (list == nullptr) {
                return;
            }
            for (const json::Value& item : list->items) {
                if (item.kind == json::Value::Kind::String && into.size() < kMaxRows) {
                    into.push_back(shown_text(item.text, 32));
                }
            }
        };
        words(detail::member(effective, "altered", Kind::Array), out.altered);
        words(detail::member(effective, "scheduled", Kind::Array), out.scheduled);
        words(detail::member(effective, "sourced", Kind::Array), out.sourced);
        words(detail::member(data, "unsupported", Kind::Array), out.unsupported);
        if (const json::Value* active = detail::member(data, "active", Kind::Object)) {
            out.preset = shown_text(active->string_at("preset"), 48);
            const std::string why = shown_text(active->string_at("reason"), 16);
            out.preset_reason = why == "override" ? Text::nt_by_override
                                : why == "date"   ? Text::nt_by_date
                                : why == "week"   ? Text::nt_by_week
                                : why == "default" ? Text::nt_by_default
                                                   : Text::count;
        }
        const json::Value* clock = detail::member(data, "clock", Kind::Object);
        if (clock != nullptr && detail::flag_of(clock, "synchronised") == Flag::No) {
            out.clock = shown_time(clock->string_at("now")) + "  " + shown_text(clock->string_at("time_zone"), 40);
        }
    }
    return out;
}

}  // namespace synwave::hmi
