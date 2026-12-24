// =============================================================================
// SYNWAVE - core/editing.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the screen changes of RDS (GET /api/v1/rds, /api/rds/sources) and of the output level timetable
// (GET /api/power/timetable): the server's own document is kept, one thing of it is changed and the whole is sent back
// with the revision it was built on. The server checks, refuses with the reason and audits; nothing is assumed here.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "detail.hpp"
#include "json.hpp"

namespace synwave::hmi::edit {

using json::Value;
using Kind = json::Value::Kind;

// ---- values ----

inline Value text(std::string_view v) {
    Value out;
    out.kind = Kind::String;
    out.text = v;
    return out;
}
inline Value number(double v) {
    Value out;
    out.kind = Kind::Number;
    out.number = v;
    return out;
}
inline Value boolean(bool v) {
    Value out;
    out.kind = Kind::Boolean;
    out.boolean = v;
    return out;
}
inline Value none() { return Value(); }
inline Value array() {
    Value out;
    out.kind = Kind::Array;
    return out;
}
inline Value object() {
    Value out;
    out.kind = Kind::Object;
    return out;
}

// Sets or adds a member of an object.
inline void set(Value& target, std::string_view key, Value value) {
    for (auto& member : target.members) {
        if (member.first == key) {
            member.second = std::move(value);
            return;
        }
    }
    target.members.emplace_back(std::string(key), std::move(value));
}
inline void drop(Value& target, std::string_view key) {
    for (std::size_t i = 0; i < target.members.size(); ++i) {
        if (target.members[i].first == key) {
            target.members.erase(target.members.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}
// The member as an array or object to change, added empty when it is not there.
inline Value& child(Value& target, std::string_view key, Kind kind) {
    for (auto& member : target.members) {
        if (member.first == key) {
            if (member.second.kind != kind) {
                member.second = Value();
                member.second.kind = kind;
            }
            return member.second;
        }
    }
    Value empty;
    empty.kind = kind;
    target.members.emplace_back(std::string(key), std::move(empty));
    return target.members.back().second;
}

inline std::string string_of(const Value& from, std::string_view key) { return std::string(from.string_at(key)); }
inline bool flag(const Value& from, std::string_view key, bool without = false) {
    const Value* v = from.find(key);
    return v != nullptr && v->kind == Kind::Boolean ? v->boolean : without;
}
inline double num(const Value& from, std::string_view key, double without = 0) {
    const Value* v = from.find(key);
    return v != nullptr && v->kind == Kind::Number ? v->number : without;
}
inline const std::vector<Value>& list(const Value& from, std::string_view key) {
    static const std::vector<Value> nothing;
    const Value* v = from.find(key);
    return v != nullptr && v->kind == Kind::Array ? v->items : nothing;
}
// A switch of the RDS settings; what a server does not send stays as it starts there.
inline bool switched(const Value& settings, std::string_view name, bool without) {
    const Value* switches = settings.find("switches");
    return switches != nullptr ? flag(*switches, name, without) : without;
}

// A number as a person reads it: no more decimals than it has, at most `decimals`.
inline std::string plain(double value, int decimals = 2) {
    char out[40];
    std::snprintf(out, sizeof out, "%.*f", decimals, value);
    std::string s = out;
    if (s.find('.') != std::string::npos) {
        while (s.back() == '0') {
            s.pop_back();
        }
        if (s.back() == '.') {
            s.pop_back();
        }
    }
    return s;
}

// The whole of what was typed as a number (comma or point); nothing for anything else.
inline std::optional<double> typed_number(std::string typed) {
    for (char& c : typed) {
        if (c == ',') {
            c = '.';
        }
    }
    if (typed.empty() || typed.size() > 24 || typed.find_first_not_of("+-.0123456789") != std::string::npos) {
        return std::nullopt;
    }
    char* end = nullptr;
    const double value = std::strtod(typed.c_str(), &end);
    if (end != typed.c_str() + typed.size()) {
        return std::nullopt;
    }
    return value;
}

// ---- RDS ----

struct RdsDoc {
    bool loaded = false;
    long long revision = -1;
    Value settings;  // as the server holds them
    std::string on_ps, on_rt;  // what would be on air
    std::string preset;        // saved set on air, empty: the settings themselves
    bool encoder_connected = false;
    std::vector<std::string> unsupported;  // kept by the server, not sent by its encoder

    bool cannot_send(std::string_view what) const {
        for (const std::string& item : unsupported) {
            if (item == what) {
                return true;
            }
        }
        return false;
    }
    std::vector<std::string> preset_names() const {
        std::vector<std::string> out;
        for (const Value& item : list(settings, "presets")) {
            out.push_back(string_of(item, "name"));
        }
        return out;
    }
};

inline RdsDoc parse_rds(std::string_view body) {
    RdsDoc out;
    const auto doc = json::parse(body);
    const Value* data = hmi::detail::data_of(doc);
    if (data == nullptr) {
        return out;
    }
    const Value* revision = data->find("revision");
    const Value* settings = data->find("settings");
    if (revision == nullptr || revision->kind != Kind::Number || settings == nullptr || settings->kind != Kind::Object) {
        return out;
    }
    out.loaded = true;
    out.revision = static_cast<long long>(revision->number);
    out.settings = *settings;
    if (const Value* effective = data->find("effective")) {
        out.on_ps = hmi::shown_text(effective->string_at("ps"), 16);
        out.on_rt = hmi::shown_text(effective->string_at("radiotext"), 96);
    }
    if (const Value* active = data->find("active")) {
        out.preset = hmi::shown_text(active->string_at("preset"), 32);
    }
    out.encoder_connected = flag(*data, "encoder_connected");
    for (const Value& item : list(*data, "unsupported")) {
        if (item.kind == Kind::String && out.unsupported.size() < 32) {
            out.unsupported.push_back(item.text);
        }
    }
    return out;
}

// ---- data sources of RDS ----

struct SourceRow {
    std::string id, name, type, status, error, ps, radiotext;
    bool enabled = false;
    bool keeps = true;  // sending it back keeps its stored password; false: change it in Studio
};

struct SourcesDoc {
    bool loaded = false;
    long long revision = -1;
    Value sources = array();  // as they are sent back: without what only tells how they are doing
    std::vector<SourceRow> rows;
};

inline SourcesDoc parse_sources(std::string_view body) {
    SourcesDoc out;
    const auto doc = json::parse(body);
    const Value* data = hmi::detail::data_of(doc);
    if (data == nullptr) {
        return out;
    }
    const Value* revision = data->find("revision");
    const Value* sources = data->find("sources");
    if (revision == nullptr || revision->kind != Kind::Number || sources == nullptr || sources->kind != Kind::Array) {
        return out;
    }
    out.loaded = true;
    out.revision = static_cast<long long>(revision->number);
    for (const Value& item : sources->items) {
        if (item.kind != Kind::Object || out.rows.size() >= 8) {
            continue;
        }
        SourceRow row;
        row.id = hmi::shown_text(item.string_at("id"), 32);
        row.name = hmi::shown_text(item.string_at("name"), 40);
        row.type = hmi::shown_text(item.string_at("type"), 8);
        row.status = hmi::shown_text(item.string_at("status"), 24);
        row.error = hmi::shown_text(item.string_at("error"), 40);
        row.enabled = flag(item, "enabled");
        if (const Value* shown = item.find("shown")) {
            row.ps = hmi::shown_text(shown->string_at("ps"), 16);
            row.radiotext = hmi::shown_text(shown->string_at("radiotext"), 96);
        }
        // the server keeps a password it was not given only for a source with a user name
        row.keeps = !flag(item, "has_password") || !item.string_at("username").empty();
        Value kept = item;
        for (const char* key : {"status", "error", "age_s", "shown", "has_password"}) {
            drop(kept, key);
        }
        set(kept, "password", text(""));
        out.rows.push_back(std::move(row));
        out.sources.items.push_back(std::move(kept));
    }
    return out;
}

// True when the whole list can be sent back without losing a stored password.
inline bool sources_writable(const SourcesDoc& doc) {
    for (const SourceRow& row : doc.rows) {
        if (!row.keeps) {
            return false;
        }
    }
    return true;
}

// ---- output level timetable ----

struct LevelDoc {
    bool loaded = false;
    long long revision = -1;
    Value timetable;
    std::optional<double> level, configured, limit;  // dB
    bool on_air = false;
    bool simulated = false;
    std::string local_now;  // "YYYY-MM-DDTHH:MM" of the station, empty when not said
    std::string time_zone;
};

inline LevelDoc parse_level(std::string_view body) {
    LevelDoc out;
    const auto doc = json::parse(body);
    const Value* data = hmi::detail::data_of(doc);
    if (data == nullptr) {
        return out;
    }
    const Value* revision = data->find("revision");
    const Value* timetable = data->find("timetable");
    if (revision == nullptr || revision->kind != Kind::Number || timetable == nullptr || timetable->kind != Kind::Object) {
        return out;
    }
    out.loaded = true;
    out.revision = static_cast<long long>(revision->number);
    out.timetable = *timetable;
    const auto db = [data](const char* key) -> std::optional<double> {
        const Value* v = data->find(key);
        return v != nullptr && v->kind == Kind::Number && v->number >= -200 && v->number <= 100 ? std::optional<double>(v->number)
                                                                                                : std::nullopt;
    };
    out.level = db("level_db");
    out.configured = db("configured_level_db");
    out.limit = db("max_level_db");
    out.on_air = flag(*data, "on_air");
    out.simulated = flag(*data, "simulated");
    if (const Value* clock = data->find("clock")) {
        std::string local = hmi::shown_text(clock->string_at("local"), 32);
        if (local.size() >= 16) {
            local.resize(16);
            local[10] = 'T';
            out.local_now = local;
        }
        out.time_zone = hmi::shown_text(clock->string_at("time_zone"), 40);
    }
    return out;
}

// ---- time slots, of RDS and of the level ----

// One slot as the editor shows it.
struct Slot {
    bool enabled = true;
    bool dated = false;
    std::string value;  // name of a saved set, or the level in dB
    std::string from = "08:00", to = "20:00", date;
    int priority = 0;
    int days = 0x7F;  // bit 0 Monday
};

inline Slot slot_of(const Value& item, bool dated, bool level) {
    Slot out;
    out.dated = dated;
    out.enabled = flag(item, "enabled", true);
    out.value = level ? plain(num(item, "level_db"), 1) : string_of(item, "preset");
    out.from = string_of(item, "from");
    out.to = string_of(item, "to");
    out.date = string_of(item, "date");
    out.priority = static_cast<int>(num(item, "priority"));
    out.days = 0;
    for (const Value& day : list(item, "days")) {
        const int n = static_cast<int>(day.number);
        if (n >= 1 && n <= 7) {
            out.days |= 1 << (n - 1);
        }
    }
    return out;
}

inline Value value_of(const Slot& slot, bool level) {
    Value out = object();
    set(out, "enabled", boolean(slot.enabled));
    if (level) {
        set(out, "level_db", number(typed_number(slot.value).value_or(0)));
    } else {
        set(out, "preset", text(slot.value));
    }
    set(out, "from", text(slot.from));
    set(out, "to", text(slot.to));
    set(out, "priority", number(slot.priority));
    if (slot.dated) {
        set(out, "date", text(slot.date));
    } else {
        Value days = array();
        for (int i = 0; i < 7; ++i) {
            if (slot.days & (1 << i)) {
                days.items.push_back(number(i + 1));
            }
        }
        set(out, "days", std::move(days));
    }
    return out;
}

// Puts a slot into "week" or "dates" of a timetable: at `at`, or at the end when `at` is past it.
inline void put_slot(Value& table, const Slot& slot, std::size_t at, bool level) {
    Value& slots = child(table, slot.dated ? "dates" : "week", Kind::Array);
    if (at < slots.items.size()) {
        slots.items[at] = value_of(slot, level);
    } else {
        slots.items.push_back(value_of(slot, level));
    }
}
inline void remove_item(Value& holder, std::string_view key, std::size_t at) {
    Value& items = child(holder, key, Kind::Array);
    if (at < items.items.size()) {
        items.items.erase(items.items.begin() + static_cast<std::ptrdiff_t>(at));
    }
}

// ---- orders ----

enum class Target { Rds, Sources, Level };

inline const char* path_of(Target target) {
    switch (target) {
        case Target::Rds: return "/api/v1/rds/settings";
        case Target::Sources: return "/api/rds/sources";
        case Target::Level: return "/api/power/timetable";
    }
    return "";
}

// One change: the revision it was built on and the whole document changed, as JSON.
struct Change {
    Target target = Target::Rds;
    long long revision = -1;
    std::string literal;
};

// The body sent: a command for /api/v1, a plain body for the others.
inline std::string body_of(const Change& change, std::string_view command_id, std::string_view actor, std::string_view time) {
    const std::string revision = std::to_string(change.revision);
    switch (change.target) {
        case Target::Sources: return "{\"base_revision\":" + revision + ",\"sources\":" + change.literal + "}";
        case Target::Level: return "{\"base_revision\":" + revision + ",\"timetable\":" + change.literal + "}";
        case Target::Rds: break;
    }
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) +
           ",\"target\":\"rds\",\"action\":\"rds.settings\",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) +
           ",\"parameters\":{\"base_revision\":" + revision + ",\"settings\":" + change.literal + "}}";
}

// Why the server said no, in the words the screen has for it.
enum class Why { None, NoAnswer, Stale, AboveLimit, NotAllowed, Value, Other };

struct Answer {
    bool done = false;
    Why why = Why::NoAnswer;
    std::string detail;  // the field and what is wrong with it, or the code of the server
    std::optional<double> limit;  // the licensed limit, when that is why
};

inline Answer parse_answer(std::string_view body) {
    Answer out;
    const auto doc = json::parse(body);
    if (!doc) {
        return out;
    }
    if (doc->string_at("status") == "ok") {
        out.done = true;
        out.why = Why::None;
        return out;
    }
    const Value* error = doc->find("error");
    if (error == nullptr) {
        return out;
    }
    const std::string code = hmi::shown_text(error->string_at("code"), 40);
    out.why = code == "STALE_REVISION" ? Why::Stale
              : code == "PERMISSION_DENIED" ? Why::NotAllowed
              : code == "INVALID_SCHEMA" ? Why::Value
                                         : Why::Other;
    out.detail = code;
    const Value* details = error->find("details");
    if (details == nullptr) {
        return out;
    }
    if (details->string_at("reason") == "above_licensed_limit") {
        out.why = Why::AboveLimit;
        const Value* limit = details->find("licensed_limit_db");
        if (limit != nullptr && limit->kind == Kind::Number) {
            out.limit = limit->number;
        }
    }
    for (const char* key : {"problems", "errors"}) {
        const std::vector<Value>& problems = list(*details, key);
        if (problems.empty()) {
            continue;
        }
        const Value& first = problems.front();
        std::string field = string_of(first, "field");
        if (field.empty()) {
            field = string_of(first, "setting");
        }
        std::string problem = string_of(first, "problem");
        if (problem.empty()) {
            problem = string_of(first, "reason");
        }
        if (problem.find("licensed limit") != std::string::npos) {
            out.why = Why::AboveLimit;
        }
        out.detail = hmi::shown_text(field + (field.empty() ? "" : ": ") + problem, 140);
        return out;
    }
    if (!details->string_at("reason").empty()) {
        out.detail = hmi::shown_text(std::string(details->string_at("reason")), 80);
    }
    return out;
}

}  // namespace synwave::hmi::edit
