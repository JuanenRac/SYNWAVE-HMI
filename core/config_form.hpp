// =============================================================================
// SYNWAVE - core/config_form.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The settings of the equipment on the screen: what SYNWAVE-SERVER has in force (GET /api/v1/settings), how what a person
// types is checked against the catalog of SYNWAVE-CORE, the command that writes it (POST /api/v1/settings and
// /settings/rollback) and what the answer says. The server checks everything again. No setting turns RF on.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "catalog_data.hpp"
#include "json.hpp"
#include "screen_text.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxValues = 1024;

// What the history of readings takes on the disk of the server. Only reported: nothing here is written.
struct HistorySpace {
    bool valid = false;
    double bytes_per_day = 0;
    double used_bytes = 0;
    long long days_max = 0;  // days the disk has room for
};

// The settings in force. `valid` only with an answer of the server.
struct SettingsView {
    bool valid = false;
    long long generation = -1;
    bool rf_off = false;  // true only when the server says so: unknown blocks
    bool can_rollback = false;
    HistorySpace history_space;
    // key and value as JSON writes it: true, 100500000, "text"
    std::vector<std::pair<std::string, std::string>> values;

    const std::string* value(std::string_view key) const {
        for (const auto& entry : values) {
            if (entry.first == key) {
                return &entry.second;
            }
        }
        return nullptr;
    }
};

namespace form {

inline std::string number_literal(double value) {
    char text[40];
    if (value >= -1e15 && value <= 1e15 && value == std::floor(value)) {
        std::snprintf(text, sizeof text, "%.0f", value);
    } else {
        std::snprintf(text, sizeof text, "%.10g", value);
    }
    return text;
}

}  // namespace form

inline SettingsView parse_settings(std::string_view body) {
    using Kind = json::Value::Kind;
    SettingsView out;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return out;
    }
    const json::Value* data = doc->find("data");
    const json::Value* generation = data != nullptr ? data->find("generation") : nullptr;
    const json::Value* values = data != nullptr ? data->find("values") : nullptr;
    if (generation == nullptr || generation->kind != Kind::Number || !(generation->number >= 0 && generation->number <= 9e15) ||
        values == nullptr || values->kind != Kind::Object) {
        return out;
    }
    out.valid = true;
    out.generation = static_cast<long long>(generation->number);
    const json::Value* rf_off = data->find("rf_off");
    out.rf_off = rf_off != nullptr && rf_off->kind == Kind::Boolean && rf_off->boolean;
    const json::Value* rollback = data->find("can_rollback");
    out.can_rollback = rollback != nullptr && rollback->kind == Kind::Boolean && rollback->boolean;
    const json::Value* space = data->find("history_space");
    if (space != nullptr && space->kind == Kind::Object) {
        const auto amount = [space](std::string_view name) {
            const json::Value* v = space->find(name);
            return v != nullptr && v->kind == Kind::Number && v->number >= 0 && v->number <= 9e15 ? v->number : -1.0;
        };
        const double per_day = amount("bytes_per_day");
        const double used = amount("used_bytes");
        const double days = amount("days_max");
        if (per_day >= 0 && used >= 0 && days >= 0) {
            out.history_space = {true, per_day, used, static_cast<long long>(days)};
        }
    }
    for (const auto& member : values->members) {
        if (out.values.size() >= kMaxValues || member.first.size() > 96) {
            break;
        }
        const json::Value& v = member.second;
        if (v.kind == Kind::Boolean) {
            out.values.emplace_back(member.first, v.boolean ? "true" : "false");
        } else if (v.kind == Kind::Number) {
            out.values.emplace_back(member.first, form::number_literal(v.number));
        } else if (v.kind == Kind::String && v.text.size() <= 1024) {
            out.values.emplace_back(member.first, json::quote(v.text));
        }
    }
    return out;
}

// One thing that can be written: a setting of the catalog for one channel, or one limit of the alarm of a quantity.
struct Field {
    std::string key;
    std::string name;  // in the language of the screen
    SettingType type = SettingType::Number;
    std::string_view unit;
    double min = NAN;
    double max = NAN;
    double step = NAN;
    std::string_view values;  // of an enumeration, separated by commas
    int max_length = 0;
    std::string factory;  // as JSON writes it; empty: none
    bool programme = false;  // needs the permission programme, otherwise configure
    Apply apply = Apply::Live;
};

// A frequency is shown and typed in MHz.
inline bool in_mhz(const Field& field) { return field.unit == "Hz" && field.min >= 1e6; }

inline std::size_t language_index(int language) {
    return language >= 0 && language < static_cast<int>(kLanguages.size()) ? static_cast<std::size_t>(language) : 0;
}

inline bool channelled(std::string_view group) {
    for (const SettingSpec& spec : kSettingSpecs) {
        if (spec.group == group) {
            return spec.id.find("{channel}") != std::string_view::npos;
        }
    }
    return false;
}

// The settings of a group of the catalog, for a channel from 1.
inline std::vector<Field> fields_of(std::string_view group, int channel, int language) {
    std::vector<Field> out;
    for (std::size_t i = 0; i < kSettingSpecs.size(); ++i) {
        const SettingSpec& spec = kSettingSpecs[i];
        if (spec.group != group) {
            continue;
        }
        Field f;
        f.key = std::string(spec.id);
        const std::size_t at = f.key.find("{channel}");
        if (at != std::string::npos) {
            f.key.replace(at, 9, std::to_string(channel));
        }
        f.name = kSettingNames[i].name[language_index(language)];
        f.type = spec.type;
        f.unit = spec.unit;
        f.min = spec.min;
        f.max = spec.max;
        f.step = spec.step;
        f.values = spec.values;
        f.max_length = spec.max_length;
        f.factory = std::string(spec.factory);
        f.programme = spec.programme;
        f.apply = spec.apply;
        out.push_back(std::move(f));
    }
    return out;
}

// The seven limits of the alarm of a quantity, `alarm.<quantity>.<field>`. Their names are the ones of the catalog keys.
inline std::vector<Field> limit_fields(std::size_t quantity, int language) {
    std::vector<Field> out;
    if (quantity >= kLimits.size()) {
        return out;
    }
    const LimitSpec& spec = kLimits[quantity];
    constexpr std::string_view kFields[] = {"low_alarm", "low_warning", "high_warning", "high_alarm",
                                            "hysteresis", "raise_delay_ms", "clear_delay_ms"};
    constexpr Text kNames[] = {Text::lim_low_alarm, Text::lim_low_warning, Text::lim_high_warning, Text::lim_high_alarm,
                               Text::lim_hysteresis, Text::lim_raise, Text::lim_clear};
    for (std::size_t i = 0; i < 7; ++i) {
        Field f;
        f.key = "alarm." + std::string(spec.id) + "." + std::string(kFields[i]);
        f.name = text(kNames[i], language);
        f.unit = i < 5 ? spec.unit : std::string_view("ms");
        f.factory = std::string(spec.factory[i]);
        out.push_back(std::move(f));
    }
    return out;
}

// A size as a person reads it, in decimal units.
inline std::string size_words(double bytes) {
    constexpr const char* kUnits[] = {"B", "kB", "MB", "GB", "TB"};
    std::size_t unit = 0;
    while (bytes >= 999.5 && unit + 1 < 5) {
        bytes /= 1000.0;
        ++unit;
    }
    char out[32];
    std::snprintf(out, sizeof out, unit > 0 && bytes < 9.95 ? "%.1f %s" : "%.0f %s", bytes, kUnits[unit]);
    return out;
}

// The line under the days of history kept; empty when the server does not report the space.
inline std::string history_space_line(const HistorySpace& space, int language) {
    if (!space.valid) {
        return {};
    }
    std::string line = text(Text::cfg_history_space, language);
    const std::pair<std::string_view, std::string> parts[] = {
        {"{0}", size_words(space.used_bytes)}, {"{1}", size_words(space.bytes_per_day)}, {"{2}", std::to_string(space.days_max)}};
    for (const auto& part : parts) {
        const std::size_t at = line.find(part.first);
        if (at != std::string::npos) {
            line.replace(at, part.first.size(), part.second);
        }
    }
    return line;
}

// The value in force as a person reads it; "-" when there is none.
inline std::string shown_setting(const Field& field, const SettingsView& view, int language) {
    const std::string* written = view.value(field.key);
    const std::string literal = written != nullptr ? *written : field.factory;
    if (literal.empty()) {
        return "-";
    }
    if (field.type == SettingType::Boolean) {
        return text(literal == "true" ? Text::yes : Text::word_no, language);
    }
    if (literal.front() == '"') {
        const auto parsed = json::parse(literal);
        const std::string value = parsed ? parsed->text : std::string();
        return value.empty() ? std::string("-") : value;
    }
    if (in_mhz(field)) {
        char out[32];
        std::snprintf(out, sizeof out, "%.2f MHz", std::strtod(literal.c_str(), nullptr) / 1e6);
        return out;
    }
    return field.unit.empty() || field.unit == "ratio" || field.unit == "count" ? literal
                                                                                : literal + " " + std::string(field.unit);
}

// What is offered to type over: the value without its unit, in MHz for a frequency.
inline std::string editable(const Field& field, const SettingsView& view) {
    const std::string* written = view.value(field.key);
    const std::string literal = written != nullptr ? *written : field.factory;
    if (!literal.empty() && literal.front() == '"') {
        const auto parsed = json::parse(literal);
        return parsed ? parsed->text : std::string();
    }
    if (in_mhz(field) && !literal.empty()) {
        return form::number_literal(std::strtod(literal.c_str(), nullptr) / 1e6);
    }
    return literal;
}

// The values of an enumeration.
inline std::vector<std::string> options_of(const Field& field) {
    std::vector<std::string> out;
    std::string_view left = field.values;
    while (!left.empty()) {
        const std::size_t comma = left.find(',');
        out.emplace_back(left.substr(0, comma));
        left = comma == std::string_view::npos ? std::string_view() : left.substr(comma + 1);
    }
    return out;
}

// The range, step or length allowed, in Latin letters; empty when there is nothing to say.
inline std::string range_of(const Field& field) {
    if (field.type == SettingType::Text) {
        return "max. " + std::to_string(field.max_length);
    }
    if (std::isnan(field.min) || std::isnan(field.max)) {
        return {};
    }
    const double scale = in_mhz(field) ? 1e6 : 1;
    std::string out = form::number_literal(field.min / scale) + " ... " + form::number_literal(field.max / scale);
    const std::string unit = in_mhz(field) ? "MHz" : std::string(field.unit);
    if (!unit.empty()) {
        out += " " + unit;
    }
    if (!std::isnan(field.step)) {
        out += "  /  " + form::number_literal(field.step / scale);
    }
    return out;
}

// What was typed as the value to send, or nothing when the catalog does not allow it. The same checks as the server.
inline std::optional<std::string> literal_of(const Field& field, std::string_view typed) {
    if (field.type == SettingType::Boolean) {
        return typed == "true" || typed == "false" ? std::optional<std::string>(std::string(typed)) : std::nullopt;
    }
    if (field.type == SettingType::Enum) {
        for (const std::string& option : options_of(field)) {
            if (option == typed) {
                const bool numeric = option.find_first_not_of("0123456789") == std::string::npos;
                return numeric ? option : json::quote(option);
            }
        }
        return std::nullopt;
    }
    if (field.type == SettingType::Text) {
        int letters = 0;
        for (const char c : typed) {
            letters += (static_cast<unsigned char>(c) & 0xC0) != 0x80 ? 1 : 0;
        }
        if (letters > field.max_length) {
            return std::nullopt;
        }
        const std::string_view key = field.key;
        const auto ends = [key](std::string_view end) {
            return key.size() >= end.size() && key.substr(key.size() - end.size()) == end;
        };
        if (ends(".rds_pi") && (typed.size() != 4 || typed.find_first_not_of("0123456789abcdefABCDEF") != std::string_view::npos)) {
            return std::nullopt;
        }
        if (ends(".rds_af_mhz") && !typed.empty()) {
            std::string_view left = typed;
            for (bool more = true; more;) {
                const std::size_t comma = left.find(',');
                const std::string part(left.substr(0, comma));
                char* end = nullptr;
                const double mhz = std::strtod(part.c_str(), &end);
                if (end == part.c_str() || *end != '\0' || !(mhz >= 87.6 && mhz <= 107.9)) {
                    return std::nullopt;
                }
                more = comma != std::string_view::npos;
                left = more ? left.substr(comma + 1) : std::string_view();
            }
        }
        return json::quote(typed);
    }
    const std::string digits(typed);
    char* end = nullptr;
    double value = std::strtod(digits.c_str(), &end);
    if (digits.empty() || digits.find_first_not_of("0123456789.+-") != std::string::npos || end != digits.c_str() + digits.size() ||
        !std::isfinite(value)) {
        return std::nullopt;
    }
    if (in_mhz(field)) {
        value = std::round(value * 1e6);
    }
    if (field.type == SettingType::Integer && value != std::floor(value)) {
        return std::nullopt;
    }
    if ((!std::isnan(field.min) && value < field.min) || (!std::isnan(field.max) && value > field.max)) {
        return std::nullopt;
    }
    if (!std::isnan(field.step) && field.step > 0) {
        const double steps = (value - (std::isnan(field.min) ? 0 : field.min)) / field.step;
        if (std::fabs(steps - std::round(steps)) > 1e-6) {
            return std::nullopt;
        }
    }
    return form::number_literal(value);
}

// The body of a change (`key` and `literal`) or, with an empty key, of going back to the values before the last one.
inline std::string settings_command(std::string_view command_id, std::string_view actor, std::string_view time,
                                    long long generation, std::string_view key, std::string_view literal, bool confirm) {
    std::string parameters = "{\"base_generation\":" + std::to_string(generation);
    if (!key.empty()) {
        parameters += ",\"changes\":{" + json::quote(key) + ":" + std::string(literal) + "}";
    }
    parameters += std::string(",\"confirm\":") + (confirm ? "true" : "false") + "}";
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) +
           ",\"target\":\"settings\",\"action\":" + (key.empty() ? "\"settings.rollback\"" : "\"settings.write\"") +
           ",\"timestamp_utc\":" + json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) +
           ",\"parameters\":" + parameters + "}";
}

struct WriteResult {
    bool done = false;
    std::string why;  // the code of the server and the reason of each setting; empty: it did not answer
};

inline WriteResult parse_write(std::string_view body) {
    using Kind = json::Value::Kind;
    WriteResult out;
    const auto doc = json::parse(body);
    if (!doc) {
        return out;
    }
    if (doc->string_at("status") == "ok") {
        out.done = true;
        return out;
    }
    const json::Value* error = doc->find("error");
    if (error == nullptr) {
        return out;
    }
    out.why = std::string(error->string_at("code").substr(0, 40));
    const json::Value* details = error->find("details");
    if (details != nullptr) {
        if (!details->string_at("reason").empty()) {
            out.why += ": " + std::string(details->string_at("reason").substr(0, 80));
        }
        const json::Value* errors = details->find("errors");
        if (errors != nullptr && errors->kind == Kind::Array && !errors->items.empty()) {
            const auto setting = errors->items.front().string_at("setting");
            out.why += ": " + (setting.empty() ? std::string() : std::string(setting.substr(0, 60)) + " - ") +
                       std::string(errors->items.front().string_at("reason").substr(0, 80));
        }
    }
    return out;
}

// What to say of an answer to the renewal of the time without a reference.
enum class RenewNote { None, DabWaits, NoPeriod, Refused };

inline RenewNote renew_note(std::string_view body) {
    const WriteResult result = parse_write(body);
    if (result.done) {
        return RenewNote::None;
    }
    if (result.why.find("dab_needs_reference") != std::string::npos) {
        return RenewNote::DabWaits;
    }
    return result.why.find("period_not_configured") != std::string::npos ? RenewNote::NoPeriod : RenewNote::Refused;
}

}  // namespace synwave::hmi
