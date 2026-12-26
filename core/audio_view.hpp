// =============================================================================
// SYNWAVE - core/audio_view.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The points of the audio path as the screen reads them (GET /api/audio and /api/audio/meters).
#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxAudioSources = 40;

struct AudioPoint {
    std::string point;  // stream, encoder_in, encoder_out, processor_in or processor_out
    bool simulated = true;
    std::array<std::optional<float>, 2> peak, rms;
};

struct AudioSource {
    std::string id, name;
    std::vector<AudioPoint> points;
};

struct AudioView {
    bool loaded = false;
    bool listen = false;  // the server has listening switched on
    std::vector<AudioSource> sources;
    std::string metered;  // the source of the levels
    std::vector<AudioPoint> levels;

    const AudioSource* source(std::string_view id) const {
        for (const AudioSource& one : sources) {
            if (one.id == id) {
                return &one;
            }
        }
        return nullptr;
    }
    const AudioPoint* level(std::string_view point) const {
        for (const AudioPoint& one : levels) {
            if (one.point == point) {
                return &one;
            }
        }
        return nullptr;
    }
    bool any_simulated() const {
        for (const AudioPoint& one : levels) {
            if (one.simulated) {
                return true;
            }
        }
        return false;
    }
};

inline bool audio_point_out(std::string_view point) { return point == "encoder_out" || point == "processor_out"; }

namespace audio_detail {

using Kind = json::Value::Kind;

inline const json::Value* member(const json::Value* object, std::string_view key, Kind kind) {
    const json::Value* found = object == nullptr ? nullptr : object->find(key);
    return found != nullptr && found->kind == kind ? found : nullptr;
}

inline std::vector<AudioPoint> points(const json::Value* list) {
    std::vector<AudioPoint> out;
    if (list == nullptr) {
        return out;
    }
    for (const json::Value& item : list->items) {
        if (out.size() >= 5) {
            break;
        }
        AudioPoint point;
        point.point = std::string(item.string_at("point").substr(0, 16));
        const json::Value* simulated = member(&item, "simulated", Kind::Boolean);
        point.simulated = simulated == nullptr || simulated->boolean;
        const auto pair = [&item](const char* key, std::array<std::optional<float>, 2>& into) {
            if (const json::Value* values = member(&item, key, Kind::Array)) {
                for (std::size_t side = 0; side < 2 && side < values->items.size(); ++side) {
                    if (values->items[side].kind == Kind::Number) {
                        into[side] = static_cast<float>(values->items[side].number);
                    }
                }
            }
        };
        pair("peak_dbfs", point.peak);
        pair("rms_dbfs", point.rms);
        if (!point.point.empty()) {
            out.push_back(std::move(point));
        }
    }
    return out;
}

}  // namespace audio_detail

// The answer of GET /api/audio. Without one it is not loaded.
inline AudioView parse_audio(std::string_view body) {
    using namespace audio_detail;
    AudioView out;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return out;
    }
    const json::Value* data = member(&*doc, "data", Kind::Object);
    const json::Value* sources = member(data, "sources", Kind::Array);
    if (sources == nullptr) {
        return out;
    }
    out.loaded = true;
    const json::Value* listen = member(data, "listen", Kind::Boolean);
    out.listen = listen != nullptr && listen->boolean;
    for (const json::Value& item : sources->items) {
        if (out.sources.size() < kMaxAudioSources && !item.string_at("id").empty()) {
            out.sources.push_back({std::string(item.string_at("id").substr(0, 16)), std::string(item.string_at("name").substr(0, 64)),
                                   points(member(&item, "points", Kind::Array))});
        }
    }
    return out;
}

// The answer of GET /api/audio/meters, put into the view.
inline void apply_audio_meters(std::string_view body, AudioView& view) {
    using namespace audio_detail;
    view.metered.clear();
    view.levels.clear();
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return;
    }
    const json::Value* data = member(&*doc, "data", Kind::Object);
    if (data == nullptr) {
        return;
    }
    view.metered = std::string(data->string_at("source").substr(0, 16));
    view.levels = points(member(data, "points", Kind::Array));
}

}  // namespace synwave::hmi
