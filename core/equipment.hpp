// =============================================================================
// SYNWAVE - core/equipment.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the factory made the equipment for and its power model, as GET /api/v1/equipment of SYNWAVE-SERVER says it, with
// the same names. The screen only hides or disables what the profile says is not available. Without a profile (a server
// without the route, no answer, a USB link that does not send it) everything is available. The STATE message of the USB
// link carries the same object under "equipment".
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

struct FactoryProfile {
    struct PowerModel {
        std::string id;  // empty: null
        std::string pa_module_type;
        std::optional<double> pa_modules, max_fm_w, max_dab_w, max_level_dbm;
    };
    struct Features {
        bool fm = true, rds = true, dab = true, dab_multiplex = true, dab_streaming = true, eti_edi = true, fm_and_dab = true;
    };
    std::string source;      // default, factory or unreadable
    std::string purpose;     // FM, DAB or FM_DAB; empty: null
    std::string dac_module;  // ECO or PRO; empty: null
    PowerModel power_model;
    Features features;
    std::vector<std::string> setting_groups;  // empty: all of them
};

namespace equipment {

using Kind = json::Value::Kind;

inline std::string text_of(const json::Value& object, std::string_view key) {
    const json::Value* value = object.find(key);
    return value != nullptr && value->kind == Kind::String && value->text.size() <= 48 ? value->text : std::string();
}

inline std::optional<double> number_of(const json::Value& object, std::string_view key) {
    const json::Value* value = object.find(key);
    return value != nullptr && value->kind == Kind::Number ? std::optional<double>(value->number) : std::nullopt;
}

struct Flag {
    const char* name;
    bool FactoryProfile::Features::* member;
};
constexpr Flag kFlags[] = {
    {"fm", &FactoryProfile::Features::fm},
    {"rds", &FactoryProfile::Features::rds},
    {"dab", &FactoryProfile::Features::dab},
    {"dab_multiplex", &FactoryProfile::Features::dab_multiplex},
    {"dab_streaming", &FactoryProfile::Features::dab_streaming},
    {"eti_edi", &FactoryProfile::Features::eti_edi},
    {"fm_and_dab", &FactoryProfile::Features::fm_and_dab},
};

}  // namespace equipment

// From the object that holds the fields; null when it has no `features`, which is what says what there is.
inline std::shared_ptr<const FactoryProfile> equipment_from(const json::Value& data) {
    using equipment::Kind;
    const json::Value* features = data.kind == Kind::Object ? data.find("features") : nullptr;
    if (features == nullptr || features->kind != Kind::Object) {
        return nullptr;
    }
    auto out = std::make_shared<FactoryProfile>();
    // a feature that is not said is there
    for (const equipment::Flag& flag : equipment::kFlags) {
        const json::Value* value = features->find(flag.name);
        if (value != nullptr && value->kind == Kind::Boolean) {
            out->features.*flag.member = value->boolean;
        }
    }
    out->source = equipment::text_of(data, "source");
    out->purpose = equipment::text_of(data, "purpose");
    out->dac_module = equipment::text_of(data, "dac_module");
    const json::Value* power = data.find("power_model");
    if (power != nullptr && power->kind == Kind::Object) {
        out->power_model.id = equipment::text_of(*power, "id");
        out->power_model.pa_module_type = equipment::text_of(*power, "pa_module_type");
        out->power_model.pa_modules = equipment::number_of(*power, "pa_modules");
        out->power_model.max_fm_w = equipment::number_of(*power, "max_fm_w");
        out->power_model.max_dab_w = equipment::number_of(*power, "max_dab_w");
        out->power_model.max_level_dbm = equipment::number_of(*power, "max_level_dbm");
    }
    const json::Value* groups = data.find("setting_groups");
    if (groups != nullptr && groups->kind == Kind::Array) {
        for (const json::Value& group : groups->items) {
            if (group.kind == Kind::String && group.text.size() <= 24 && out->setting_groups.size() < 16) {
                out->setting_groups.push_back(group.text);
            }
        }
    }
    return out;
}

// The answer of GET /api/v1/equipment; null when it is not one.
inline std::shared_ptr<const FactoryProfile> parse_equipment(std::string_view body) {
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return nullptr;
    }
    const json::Value* data = doc->find("data");
    return data == nullptr ? nullptr : equipment_from(*data);
}

// As the STATE message carries it.
inline std::string to_json(const FactoryProfile& profile) {
    std::string out = "{\"source\":" + json::quote(profile.source) + ",\"purpose\":" + json::quote(profile.purpose) +
                      ",\"dac_module\":" + json::quote(profile.dac_module) + ",\"features\":{";
    const char* comma = "";
    for (const equipment::Flag& flag : equipment::kFlags) {
        out += std::string(comma) + "\"" + flag.name + "\":" + (profile.features.*flag.member ? "true" : "false");
        comma = ",";
    }
    out += "},\"power_model\":{\"id\":" + json::quote(profile.power_model.id) +
           ",\"pa_module_type\":" + json::quote(profile.power_model.pa_module_type);
    const std::pair<const char*, std::optional<double>> numbers[] = {{"pa_modules", profile.power_model.pa_modules},
                                                                     {"max_fm_w", profile.power_model.max_fm_w},
                                                                     {"max_dab_w", profile.power_model.max_dab_w},
                                                                     {"max_level_dbm", profile.power_model.max_level_dbm}};
    for (const auto& number : numbers) {
        if (number.second) {
            out += std::string(",\"") + number.first + "\":" + std::to_string(*number.second);
        }
    }
    out += "},\"setting_groups\":[";
    comma = "";
    for (const std::string& group : profile.setting_groups) {
        out += comma + json::quote(group);
        comma = ",";
    }
    return out + "]}";
}

}  // namespace synwave::hmi
