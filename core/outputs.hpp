// =============================================================================
// SYNWAVE - core/outputs.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Every FM and DAB output at once (GET /api/v1/outputs). What the server does not say is shown as a dash, never as 0
// or as "no".
#pragma once

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"
#include "menu.hpp"

namespace synwave::hmi {

constexpr std::size_t kOutputsPerBand = 8;

struct OutputItem {
    bool fm = false;
    int channel = 0;
    bool enabled = false;
    bool hardware = false;          // the answer says the figures come from hardware
    std::string frequency = "-";    // MHz
    std::string name = "-";         // station name (FM) or ensemble label (DAB)
    std::string deviation = "-";    // FM only
    std::string block = "-";        // DAB only, like the three that follow
    std::string services = "-";
    std::string capacity = "-";     // capacity units used
    std::string chain;              // link and state of the chain service; empty: none
};

namespace outputs {

using Kind = json::Value::Kind;

inline std::string text_of(const json::Value& item, std::string_view key) {
    const json::Value* value = item.find(key);
    if (value == nullptr || value->kind != Kind::String || value->text.empty()) {
        return "-";
    }
    std::string out = value->text.substr(0, 48);
    for (char& c : out) {
        if (static_cast<unsigned char>(c) < 0x20) {
            c = ' ';
        }
    }
    return out;
}

inline std::string number_of(const json::Value& item, std::string_view key, double divide, const char* format) {
    const json::Value* value = item.find(key);
    if (value == nullptr || value->kind != Kind::Number || !(value->number >= 0 && value->number <= 1e12)) {
        return "-";
    }
    char text[32];
    std::snprintf(text, sizeof text, format, value->number / divide);
    return text;
}

inline void band(const json::Value* list, bool fm, bool hardware, std::vector<OutputItem>& out) {
    if (list == nullptr || list->kind != Kind::Array) {
        return;
    }
    std::size_t taken = 0;
    for (const json::Value& item : list->items) {
        const json::Value* channel = item.kind == Kind::Object ? item.find("channel") : nullptr;
        if (channel == nullptr || channel->kind != Kind::Number || !(channel->number >= 1 && channel->number <= kOutputsPerBand) ||
            taken >= kOutputsPerBand) {
            continue;
        }
        OutputItem entry;
        entry.fm = fm;
        entry.channel = static_cast<int>(channel->number);
        const json::Value* enabled = item.find("enabled");
        entry.enabled = enabled != nullptr && enabled->kind == Kind::Boolean && enabled->boolean;
        // a figure that does not come from hardware is never shown as if it did
        const json::Value* quality = item.find("quality");
        const json::Value* on_air = item.find("on_air");
        entry.hardware = hardware && quality != nullptr && quality->kind == Kind::String &&
                         !(on_air != nullptr && on_air->kind == Kind::Boolean && !on_air->boolean);
        entry.frequency = number_of(item, "frequency_hz", 1e6, fm ? "%.2f MHz" : "%.3f MHz");
        if (fm) {
            entry.name = text_of(item, "name");
            entry.deviation = number_of(item, "deviation_peak_hz", 1, "%.0f Hz");
        } else {
            entry.name = text_of(item, "label");
            entry.block = text_of(item, "block");
            entry.services = number_of(item, "services", 1, "%.0f");
            entry.capacity = number_of(item, "used_cu", 1, "%.0f/864 CU");
            const json::Value* chain = item.find("chain");
            if (chain != nullptr && chain->kind == Kind::Object) {
                const std::string state = text_of(*chain, "state");
                entry.chain = text_of(*chain, "link") + (state == "-" ? std::string() : " / " + state);
            }
        }
        out.push_back(entry);
        ++taken;
    }
}

}  // namespace outputs

// The outputs of an answer, FM first; empty when there is no answer or the server does not offer the list.
inline std::vector<OutputItem> parse_outputs(std::string_view body) {
    std::vector<OutputItem> out;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return out;
    }
    const json::Value* data = doc->find("data");
    if (data == nullptr || data->kind != outputs::Kind::Object) {
        return out;
    }
    const bool hardware = data->string_at("origin") == "HARDWARE";
    outputs::band(data->find("fm"), true, hardware, out);
    outputs::band(data->find("dab"), false, hardware, out);
    return out;
}

// What is switched on according to that list (kModeFm | kModeDab); -1 when the answer does not say.
inline int modes_of(const std::vector<OutputItem>& outputs) {
    if (outputs.empty()) {
        return -1;
    }
    int modes = 0;
    for (const OutputItem& item : outputs) {
        if (item.enabled) {
            modes |= item.fm ? kModeFm : kModeDab;
        }
    }
    return modes;
}

}  // namespace synwave::hmi
