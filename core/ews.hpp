// =============================================================================
// SYNWAVE - core/ews.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Emergency warning (EWS) launched from the screen. Off as shipped; a person signed in with their PIN (or, where the
// server has no PIN sign in, the technician code) and a confirmation. The server decides and does it: the screen only
// asks, and shows what the server says. A server without the route has no warning to launch.
//   GET  /api/v1/ews   data: enabled, active, since, until, actor, simulated
//   POST /api/v1/ews   command envelope, action "ews.start" or "ews.stop", parameters {"confirm":true}
#pragma once

#include <string>
#include <string_view>

#include "json.hpp"

namespace synwave::hmi {

constexpr const char* kEwsPath = "/api/v1/ews";

struct EwsView {
    bool offered = false;  // the server has it and it is switched on there
    bool loaded = false;   // the server answered
    bool active = false;
    bool simulated = false;
    std::string since, until, actor;
};

inline EwsView parse_ews(std::string_view body) {
    EwsView out;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return out;
    }
    const json::Value* data = doc->find("data");
    if (data == nullptr || data->kind != json::Value::Kind::Object) {
        return out;
    }
    const auto yes = [data](std::string_view key) {
        const json::Value* value = data->find(key);
        return value != nullptr && value->kind == json::Value::Kind::Boolean && value->boolean;
    };
    const auto words = [data](std::string_view key) {
        std::string kept;
        for (const char c : data->string_at(key).substr(0, 40)) {
            kept.push_back(static_cast<unsigned char>(c) < 0x20 || c == 0x7f ? ' ' : c);
        }
        return kept;
    };
    out.loaded = true;
    out.offered = yes("enabled");
    out.active = yes("active");
    out.simulated = yes("simulated");
    out.since = words("since");
    out.until = words("until");
    out.actor = words("actor");
    return out;
}

// Empty when the actor cannot be written: nothing is then sent.
inline std::string ews_command(const std::string& command_id, const std::string& actor, const std::string& time, bool start) {
    std::string quoted;
    for (const char c : actor) {
        if (static_cast<unsigned char>(c) < 0x20) {
            return {};
        }
        if (c == '"' || c == '\\') {
            quoted.push_back('\\');
        }
        quoted.push_back(c);
    }
    if (quoted.empty() || command_id.empty()) {
        return {};
    }
    return "{\"command_id\":\"" + command_id + "\",\"actor\":\"" + quoted + "\",\"target\":\"ews\",\"action\":\"" +
           (start ? "ews.start" : "ews.stop") + "\",\"timestamp_utc\":\"" +
           (time.empty() ? std::string("1970-01-01T00:00:00Z") : time) + "\",\"parameters\":{\"confirm\":true}}";
}

}  // namespace synwave::hmi
