// =============================================================================
// SYNWAVE - core/processor_view.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The audio processor as the screen reads it (GET /api/processor and GET /api/processor/meters): the stages and limits
// of the catalog, the settings of every unit, the presets and the meters of one unit. FM and DAB are apart. A change is
// POST /api/processor/units/{unit} with on, bypass, preset or values; the server checks it and decides.
#pragma once

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxProcessorUnits = 16;
constexpr std::size_t kMaxProcessorPresets = 40;
constexpr std::size_t kProcessorBands = 10;  // of the spectrum
constexpr const char* kProcessorPath = "/api/processor";
constexpr const char* kProcessorPresetsPath = "/api/processor/presets";

struct ProcessorParam {
    std::string key;
    std::string unit;  // as written after a figure
    bool choice = false;
    std::vector<std::string> choices;
    std::size_t count = 1;  // above 1: one value for each band
    double minimum = 0, maximum = 0;
};

struct ProcessorStage {
    std::string id;
    std::string switch_key;  // empty: the stage has no switch of its own
    std::vector<ProcessorParam> params;
};

// A setting: a switch, one or several numbers, or a chosen word.
struct ProcessorValue {
    std::string key;
    bool is_switch = false;
    bool on = false;
    std::vector<double> numbers;
    std::string word;
};

struct ProcessorUnit {
    std::string id;  // fm:1 ... dab:8
    bool fm = true;
    int channel = 1;
    bool on = false;
    bool bypass = false;
    std::vector<ProcessorValue> values;

    const ProcessorValue* value(std::string_view key) const {
        for (const ProcessorValue& one : values) {
            if (one.key == key) {
                return &one;
            }
        }
        return nullptr;
    }
};

struct ProcessorPreset {
    std::string id;
    std::string name;
    bool fm = true;
};

// The meters of one unit at one moment.
struct ProcessorFrame {
    bool loaded = false;
    std::string unit;
    std::vector<std::string> active;  // the stages that change the sound now
    std::array<std::optional<float>, 2> input_peak, input_rms, output_peak, output_rms;
    std::optional<float> momentary, short_term, integrated;
    std::optional<float> agc_gain, limiter_reduction, leveller_gain;
    std::vector<float> band_reduction;
    std::vector<float> input_spectrum, output_spectrum;
    bool mpx = false;
    std::optional<float> deviation, deviation_limit, pilot, mpx_power;

    bool runs(std::string_view stage) const {
        for (const std::string& one : active) {
            if (one == stage) {
                return true;
            }
        }
        return false;
    }
};

struct ProcessorView {
    bool loaded = false;
    bool simulated = false;
    std::vector<ProcessorStage> fm_stages, dab_stages;
    std::vector<ProcessorUnit> units;
    std::vector<ProcessorPreset> presets;
    ProcessorFrame frame;

    const ProcessorUnit* unit(bool fm, int channel) const {
        for (const ProcessorUnit& one : units) {
            if (one.fm == fm && one.channel == channel) {
                return &one;
            }
        }
        return nullptr;
    }
    bool has(bool fm) const {
        for (const ProcessorUnit& one : units) {
            if (one.fm == fm) {
                return true;
            }
        }
        return false;
    }
};

inline std::string processor_unit_id(bool fm, int channel) { return std::string(fm ? "fm:" : "dab:") + std::to_string(channel); }
inline std::string processor_unit_path(const std::string& unit) { return std::string(kProcessorPath) + "/units/" + unit; }
inline std::string processor_meters_path(const std::string& unit) { return std::string(kProcessorPath) + "/meters?unit=" + unit; }

inline std::string processor_number(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.10g", value);
    return text;
}

// A figure typed by a person (a comma or a point), inside the limits of the setting.
inline std::optional<double> processor_typed(const ProcessorParam& param, std::string typed) {
    for (char& c : typed) {
        if (c == ',') {
            c = '.';
        }
    }
    char* end = nullptr;
    const double value = std::strtod(typed.c_str(), &end);
    if (typed.empty() || end != typed.c_str() + typed.size() || !(value >= param.minimum && value <= param.maximum)) {
        return std::nullopt;
    }
    return value;
}

inline std::string processor_on_body(bool on) { return std::string("{\"on\":") + (on ? "true}" : "false}"); }
inline std::string processor_bypass_body(bool on) { return std::string("{\"bypass\":") + (on ? "true}" : "false}"); }
inline std::string processor_preset_body(const std::string& id) { return "{\"preset\":" + json::quote(id) + "}"; }
inline std::string processor_value_body(const std::string& key, const std::string& literal) {
    return "{\"values\":{" + json::quote(key) + ":" + literal + "}}";
}

inline std::string processor_literal(const ProcessorValue& value) {
    if (value.is_switch) {
        return value.on ? "true" : "false";
    }
    if (value.numbers.empty()) {
        return json::quote(value.word);
    }
    std::string out;
    for (const double number : value.numbers) {
        out += (out.empty() ? "" : ",") + processor_number(number);
    }
    return value.numbers.size() > 1 ? "[" + out + "]" : out;
}

// The settings of a unit saved under a name, in its band.
inline std::string processor_save_body(const ProcessorUnit& unit, const std::string& name) {
    std::string values;
    for (const ProcessorValue& one : unit.values) {
        values += (values.empty() ? "" : ",") + json::quote(one.key) + ":" + processor_literal(one);
    }
    return std::string("{\"band\":\"") + (unit.fm ? "fm" : "dab") + "\",\"name\":" + json::quote(name) + ",\"values\":{" + values + "}}";
}

namespace processor_detail {

using Kind = json::Value::Kind;

inline const json::Value* member(const json::Value* object, std::string_view key, Kind kind) {
    const json::Value* found = object == nullptr ? nullptr : object->find(key);
    return found != nullptr && found->kind == kind ? found : nullptr;
}

inline bool yes(const json::Value* object, std::string_view key) {
    const json::Value* found = member(object, key, Kind::Boolean);
    return found != nullptr && found->boolean;
}

inline std::optional<float> figure(const json::Value* object, std::string_view key) {
    const json::Value* found = member(object, key, Kind::Number);
    return found == nullptr ? std::nullopt : std::optional<float>(static_cast<float>(found->number));
}

inline std::string word(const json::Value* object, std::string_view key, std::size_t limit) {
    return object == nullptr ? std::string() : std::string(object->string_at(key).substr(0, limit));
}

inline std::vector<float> figures(const json::Value* object, std::string_view key) {
    std::vector<float> out;
    if (const json::Value* list = member(object, key, Kind::Array)) {
        for (const json::Value& one : list->items) {
            if (out.size() < kProcessorBands) {
                out.push_back(one.kind == Kind::Number ? static_cast<float>(one.number) : 0.0F);
            }
        }
    }
    return out;
}

inline void pair_of(const json::Value* object, std::string_view key, std::array<std::optional<float>, 2>& out) {
    const std::vector<float> read = figures(object, key);
    for (std::size_t side = 0; side < 2 && side < read.size(); ++side) {
        out[side] = read[side];
    }
}

inline std::vector<ProcessorStage> stages(const json::Value* band) {
    std::vector<ProcessorStage> out;
    const json::Value* list = member(band, "stages", Kind::Array);
    if (list == nullptr) {
        return out;
    }
    for (const json::Value& item : list->items) {
        if (out.size() >= 12) {
            break;
        }
        ProcessorStage stage;
        stage.id = word(&item, "id", 24);
        stage.switch_key = word(&item, "switch", 40);
        if (const json::Value* params = member(&item, "params", Kind::Array)) {
            for (const json::Value& entry : params->items) {
                ProcessorParam param;
                param.key = word(&entry, "key", 40);
                param.unit = word(&entry, "unit", 8);
                param.choice = entry.string_at("type") == "choice";
                if (const json::Value* choices = member(&entry, "choices", Kind::Array)) {
                    for (const json::Value& one : choices->items) {
                        if (one.kind == Kind::String && param.choices.size() < 8) {
                            param.choices.push_back(one.text.substr(0, 12));
                        }
                    }
                }
                const std::optional<float> count = figure(&entry, "count");
                param.count = count && *count >= 1 && *count <= 8 ? static_cast<std::size_t>(*count) : 1;
                if (const json::Value* low = member(&entry, "min", Kind::Number)) {
                    param.minimum = low->number;
                }
                if (const json::Value* high = member(&entry, "max", Kind::Number)) {
                    param.maximum = high->number;
                }
                if (!param.key.empty() && stage.params.size() < 12) {
                    stage.params.push_back(std::move(param));
                }
            }
        }
        if (!stage.id.empty()) {
            out.push_back(std::move(stage));
        }
    }
    return out;
}

inline ProcessorUnit unit_of(const json::Value& item) {
    ProcessorUnit unit;
    unit.id = word(&item, "id", 8);
    unit.fm = item.string_at("band") == "fm";
    const std::optional<float> channel = figure(&item, "channel");
    unit.channel = channel && *channel >= 1 && *channel <= 8 ? static_cast<int>(*channel) : 1;
    unit.on = yes(&item, "on");
    unit.bypass = yes(&item, "bypass");
    if (const json::Value* values = member(&item, "values", Kind::Object)) {
        for (const auto& entry : values->members) {
            ProcessorValue one;
            one.key = entry.first.substr(0, 40);
            const json::Value& read = entry.second;
            if (read.kind == Kind::Boolean) {
                one.is_switch = true;
                one.on = read.boolean;
            } else if (read.kind == Kind::Number) {
                one.numbers.push_back(read.number);
            } else if (read.kind == Kind::Array) {
                for (const json::Value& number : read.items) {
                    if (number.kind == Kind::Number && one.numbers.size() < 8) {
                        one.numbers.push_back(number.number);
                    }
                }
            } else if (read.kind == Kind::String) {
                one.word = read.text.substr(0, 12);
            } else {
                continue;
            }
            if (unit.values.size() < 40) {
                unit.values.push_back(std::move(one));
            }
        }
    }
    return unit;
}

}  // namespace processor_detail

// The answer of GET /api/processor. Without one it is not loaded.
inline ProcessorView parse_processor(std::string_view body) {
    using namespace processor_detail;
    ProcessorView out;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return out;
    }
    const json::Value* data = member(&*doc, "data", Kind::Object);
    const json::Value* bands = member(member(data, "catalog", Kind::Object), "bands", Kind::Object);
    const json::Value* units = member(data, "units", Kind::Array);
    if (bands == nullptr || units == nullptr) {
        return out;
    }
    out.loaded = true;
    out.simulated = yes(data, "simulated");
    out.fm_stages = stages(member(bands, "fm", Kind::Object));
    out.dab_stages = stages(member(bands, "dab", Kind::Object));
    for (const json::Value& item : units->items) {
        if (out.units.size() < kMaxProcessorUnits) {
            out.units.push_back(unit_of(item));
        }
    }
    if (const json::Value* presets = member(data, "presets", Kind::Array)) {
        for (const json::Value& item : presets->items) {
            if (out.presets.size() < kMaxProcessorPresets && !item.string_at("id").empty()) {
                out.presets.push_back({word(&item, "id", 40), word(&item, "name", 64), item.string_at("band") == "fm"});
            }
        }
    }
    return out;
}

// The answer of GET /api/processor/meters.
inline ProcessorFrame parse_processor_frame(std::string_view body) {
    using namespace processor_detail;
    ProcessorFrame out;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return out;
    }
    const json::Value* data = member(&*doc, "data", Kind::Object);
    const json::Value* input = member(data, "input", Kind::Object);
    const json::Value* output = member(data, "output", Kind::Object);
    if (input == nullptr || output == nullptr) {
        return out;
    }
    out.loaded = true;
    out.unit = word(data, "unit", 8);
    if (const json::Value* active = member(data, "active", Kind::Array)) {
        for (const json::Value& one : active->items) {
            if (one.kind == Kind::String && out.active.size() < 12) {
                out.active.push_back(one.text.substr(0, 24));
            }
        }
    }
    pair_of(input, "peak_dbfs", out.input_peak);
    pair_of(input, "rms_dbfs", out.input_rms);
    pair_of(output, "peak_dbfs", out.output_peak);
    pair_of(output, "rms_dbfs", out.output_rms);
    const json::Value* loudness = member(data, "loudness", Kind::Object);
    out.momentary = figure(loudness, "momentary_lufs");
    out.short_term = figure(loudness, "short_lufs");
    out.integrated = figure(loudness, "integrated_lufs");
    const json::Value* reduction = member(data, "reduction", Kind::Object);
    out.agc_gain = figure(reduction, "agc_gain_db");
    out.limiter_reduction = figure(reduction, "limiter_reduction_db");
    out.leveller_gain = figure(reduction, "leveller_gain_db");
    out.band_reduction = figures(reduction, "band_reduction_db");
    const json::Value* spectrum = member(data, "spectrum", Kind::Object);
    out.input_spectrum = figures(spectrum, "input_db");
    out.output_spectrum = figures(spectrum, "output_db");
    if (const json::Value* mpx = member(data, "mpx", Kind::Object)) {
        out.mpx = true;
        out.deviation = figure(mpx, "deviation_peak_hz");
        out.deviation_limit = figure(mpx, "limit_hz");
        out.pilot = figure(mpx, "pilot_hz");
        out.mpx_power = figure(mpx, "power_dbr");
    }
    return out;
}

}  // namespace synwave::hmi
