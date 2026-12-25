// =============================================================================
// SYNWAVE - core/live_levels.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The level stream of the server (GET /api/levels/stream, server-sent events): cutting the bytes into events and
// reading the meters of each one. A level that stopped arriving is not kept on screen.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace synwave::hmi::live {

constexpr std::uint64_t kStaleMs = 1200;       // older than this, the stream says nothing
constexpr std::size_t kMaxEvent = 48 * 1024;   // every station and channel fits; a longer one is dropped whole
constexpr std::size_t kMaxMeters = 80;

struct Meter {
    std::string id;  // station:3, chain:1:0, fm:1:audio
    std::optional<float> peak[2];
    std::optional<float> rms[2];
    bool clip[2] = {false, false};
    bool simulated = false;
};

// Cuts a byte stream of server-sent events, however it arrives, into (event, data).
class SseReader {
public:
    using Handler = std::function<void(std::string_view event, std::string_view data)>;

    void feed(std::string_view bytes, const Handler& handler) {
        for (const char c : bytes) {
            if (c != '\n') {
                if (line_.size() < kMaxEvent) {
                    line_.push_back(c);
                } else {
                    spoilt_ = true;
                }
                continue;
            }
            if (!line_.empty() && line_.back() == '\r') {
                line_.pop_back();
            }
            end_line(handler);
            line_.clear();
        }
    }

private:
    void end_line(const Handler& handler) {
        if (line_.empty()) {
            if (!spoilt_ && !data_.empty()) {
                handler(event_, data_);
            }
            event_.clear();
            data_.clear();
            spoilt_ = false;
            return;
        }
        const std::string_view view(line_);
        const auto value = [&view](std::size_t name) {
            std::string_view rest = view.substr(name);
            return !rest.empty() && rest.front() == ' ' ? rest.substr(1) : rest;
        };
        if (view.rfind("event:", 0) == 0) {
            event_ = value(6);
        } else if (view.rfind("data:", 0) == 0) {
            if (data_.size() + view.size() > kMaxEvent) {
                spoilt_ = true;
                return;
            }
            if (!data_.empty()) {
                data_.push_back('\n');
            }
            data_ += value(5);
        }
    }

    std::string line_, event_, data_;
    bool spoilt_ = false;
};

namespace detail {

inline void pair_of(const json::Value& item, const char* name, std::optional<float> (&out)[2]) {
    const json::Value* list = item.find(name);
    for (std::size_t side = 0; side < 2; ++side) {
        out[side].reset();
        if (list == nullptr || list->kind != json::Value::Kind::Array || list->items.size() <= side) {
            continue;
        }
        const json::Value& value = list->items[side];
        if (value.kind == json::Value::Kind::Number && std::isfinite(value.number)) {
            out[side] = static_cast<float>(std::clamp(value.number, -200.0, 20.0));
        }
    }
}

}  // namespace detail

// The meters of the `data` of an event `levels`; nothing when it is not one.
inline std::optional<std::vector<Meter>> parse_frame(std::string_view data) {
    const auto doc = json::parse(data);
    const json::Value* list = doc ? doc->find("meters") : nullptr;
    if (list == nullptr || list->kind != json::Value::Kind::Array) {
        return std::nullopt;
    }
    std::vector<Meter> out;
    for (const json::Value& item : list->items) {
        Meter meter;
        meter.id = std::string(item.string_at("id").substr(0, 24));
        if (meter.id.empty() || out.size() >= kMaxMeters) {
            continue;
        }
        detail::pair_of(item, "peak_dbfs", meter.peak);
        detail::pair_of(item, "rms_dbfs", meter.rms);
        const json::Value* clip = item.find("clip");
        for (std::size_t side = 0; side < 2; ++side) {
            meter.clip[side] = clip != nullptr && clip->kind == json::Value::Kind::Array && clip->items.size() > side &&
                               clip->items[side].kind == json::Value::Kind::Boolean && clip->items[side].boolean;
        }
        const json::Value* simulated = item.find("simulated");
        meter.simulated = simulated != nullptr && simulated->kind == json::Value::Kind::Boolean && simulated->boolean;
        out.push_back(std::move(meter));
    }
    return out;
}

// What the stream last said.
struct Store {
    std::vector<Meter> meters;
    std::uint64_t at_ms = 0;

    // The meter of this id while the stream is fresh, else nothing.
    const Meter* find(std::string_view id, std::uint64_t now_ms) const {
        if (at_ms == 0 || now_ms - at_ms > kStaleMs) {
            return nullptr;
        }
        for (const Meter& meter : meters) {
            if (meter.id == id) {
                return &meter;
            }
        }
        return nullptr;
    }
};

}  // namespace synwave::hmi::live
