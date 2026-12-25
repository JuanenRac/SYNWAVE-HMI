// =============================================================================
// SYNWAVE - core/preflight.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The check before putting the unit to work (GET /api/v1/preflight), as the Validation screen of Studio. Read only.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxChecks = 40;

struct PreflightCheck {
    std::string id;
    std::string result;  // PASS, BLOCK, WARNING, NOT_EVALUATED or NOT_APPLICABLE
};

struct PreflightView {
    bool loaded = false;
    bool ready = false;
    bool simulated = false;
    std::vector<PreflightCheck> checks;
};

inline PreflightView parse_preflight(std::string_view body) {
    PreflightView out;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return out;
    }
    const json::Value* data = doc->find("data");
    const json::Value* list = data == nullptr ? nullptr : data->find("checks");
    if (list == nullptr || list->kind != json::Value::Kind::Array) {
        return out;
    }
    const auto yes = [data](std::string_view key) {
        const json::Value* value = data->find(key);
        return value != nullptr && value->kind == json::Value::Kind::Boolean && value->boolean;
    };
    out.loaded = true;
    out.ready = yes("ready");
    out.simulated = yes("simulated");
    for (const json::Value& item : list->items) {
        const std::string_view id = item.string_at("id");
        if (!id.empty() && out.checks.size() < kMaxChecks) {
            out.checks.push_back({std::string(id.substr(0, 40)), std::string(item.string_at("result").substr(0, 16))});
        }
    }
    return out;
}

}  // namespace synwave::hmi
