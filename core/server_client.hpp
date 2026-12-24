// =============================================================================
// SYNWAVE - core/server_client.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the screen asks SYNWAVE-SERVER over the network and how it reads the answers (docs/API.md of the server).
// Besides the request to mute it writes the settings (core/config_form.hpp): nothing of it arms or transmits.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "json.hpp"

namespace synwave::hmi {

enum class NetMute { None, Pending, Confirmed, Unconfirmed, Failed };

// The answer of GET /api/v1/me.
struct Identity {
    std::string actor;
    bool may_read = false;
    bool may_mute = false;
    bool may_audit = false;
    bool may_configure = false;
    bool may_programme = false;
    bool may_arm = false;  // to renew the time without a reference

    // A role that reads the audit and nothing else: the state is closed to it, so it is not asked for.
    bool audit_only() const { return may_audit && !may_read; }
};

inline Identity parse_identity(std::string_view body) {
    Identity who;
    const auto doc = json::parse(body);
    if (!doc || doc->string_at("status") != "ok") {
        return who;
    }
    const json::Value* data = doc->find("data");
    if (data == nullptr) {
        return who;
    }
    who.actor = data->string_at("actor");
    const json::Value* list = data->find("permissions");
    if (who.actor.empty() || list == nullptr || list->kind != json::Value::Kind::Array) {
        return who;
    }
    for (const json::Value& item : list->items) {
        who.may_read = who.may_read || item.text == "read";
        who.may_mute = who.may_mute || item.text == "inhibit";
        who.may_audit = who.may_audit || item.text == "audit";
        who.may_configure = who.may_configure || item.text == "configure";
        who.may_programme = who.may_programme || item.text == "programme";
        who.may_arm = who.may_arm || item.text == "arm";
    }
    return who;
}

// The request to mute as GET /api/v1/system tells it. The RF is shown as silenced only on CONFIRMED.
inline NetMute parse_mute_request(std::string_view system_body) {
    const auto doc = json::parse(system_body);
    const json::Value* data = doc && doc->string_at("status") == "ok" ? doc->find("data") : nullptr;
    const json::Value* transmitter = data != nullptr ? data->find("transmitter") : nullptr;
    const json::Value* request = transmitter != nullptr ? transmitter->find("mute_request") : nullptr;
    if (request == nullptr) {
        return NetMute::None;
    }
    const std::string_view status = request->string_at("status");
    if (status == "REQUESTED") {
        return NetMute::Pending;
    }
    if (status == "CONFIRMED") {
        return NetMute::Confirmed;
    }
    if (status == "UNCONFIRMED") {
        return NetMute::Unconfirmed;
    }
    return NetMute::None;
}

// The time of the server, taken from its last answer: the screen has no clock of its own to put in a command.
inline std::string answer_time(std::string_view body) {
    const auto doc = json::parse(body);
    return doc ? std::string(doc->string_at("timestamp_utc")) : std::string();
}

// The body of POST /api/v1/rf/inhibit (schemas/command.schema.json of the server).
inline std::string mute_command(std::string_view command_id, std::string_view actor, std::string_view time) {
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) +
           ",\"target\":\"rf\",\"action\":\"rf.inhibit\",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) + "}";
}

// The body of POST /api/v1/transmitter/stop: it takes the RF off and cancels any arming. The screen has no order that arms
// or activates.
inline std::string stop_command(std::string_view command_id, std::string_view actor, std::string_view time) {
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) +
           ",\"target\":\"transmitter\",\"action\":\"transmitter.stop\",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) + "}";
}

// The body of POST /api/v1/clock/holdover/renew, sent only after a person confirmed it: a new period without the time
// reference, FM only. It arms and starts nothing.
inline std::string holdover_command(std::string_view command_id, std::string_view actor, std::string_view time) {
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) +
           ",\"target\":\"clock\",\"action\":\"holdover.renew\",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) + ",\"parameters\":{\"confirm\":true}}";
}

}  // namespace synwave::hmi
