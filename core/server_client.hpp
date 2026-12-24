// =============================================================================
// SYNWAVE - core/server_client.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the screen asks SYNWAVE-SERVER over the network and how it reads the answers (docs/API.md of the server).
// Arming and transmitting are orders of a person signed in with a PIN, who confirms them; the server has the last word.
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
    bool may_configure = false;  // to write the settings of the equipment
    bool may_change = false;     // the permission to configure itself: multiplex, RDS, timetables, tuner
    bool may_programme = false;
    bool may_arm = false;       // to arm and to renew the time without a reference
    bool may_transmit = false;  // to confirm an arming
    bool may_ack = false;       // to acknowledge an alarm
    bool may_clear = false;     // to clear a latched fault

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
        who.may_transmit = who.may_transmit || item.text == "transmit";
        who.may_ack = who.may_ack || item.text == "acknowledge";
        who.may_clear = who.may_clear || item.text == "clear_fault";
    }
    // A PIN session has no configure, and still writes the settings of the equipment that need it, and nothing else.
    who.may_change = who.may_configure;
    const json::Value* equipment = data->find("equipment_settings");
    who.may_configure = who.may_configure || (equipment != nullptr && equipment->kind == json::Value::Kind::Boolean && equipment->boolean);
    return who;
}

// How long without anybody at the screen ends a session, when the server does not say it.
constexpr std::uint32_t kIdleSeconds = 300;

// The answer of GET /api/auth/panel.
struct PanelInfo {
    bool known = false;  // the server answered, or has no such route
    bool pin = false;    // changes need a person signed in with a PIN
    bool arm = false;    // such a person may arm and transmit
    std::uint32_t idle_s = kIdleSeconds;
    int commissioned = -1;  // -1 not said, 0 never set up, 1 set up

    // Unless the server said that PINs are off, the technician code changes nothing on the equipment.
    bool needs_person() const { return !known || pin; }
};

inline PanelInfo parse_panel_info(std::string_view body) {
    PanelInfo out;
    const auto doc = json::parse(body);
    if (!doc) {
        return out;
    }
    if (const json::Value* error = doc->find("error")) {
        out.known = error->string_at("code") == "NOT_FOUND";  // a server from before PIN sign in
        return out;
    }
    const json::Value* data = doc->string_at("status") == "ok" ? doc->find("data") : nullptr;
    if (data == nullptr) {
        return out;
    }
    const auto yes = [data](const char* key) {
        const json::Value* value = data->find(key);
        return value != nullptr && value->kind == json::Value::Kind::Boolean ? static_cast<int>(value->boolean) : -1;
    };
    if (yes("pin") < 0) {
        return out;
    }
    out.known = true;
    out.pin = yes("pin") == 1;
    out.arm = yes("arm") == 1;
    out.commissioned = yes("commissioned");
    const json::Value* idle = data->find("idle_s");
    if (idle != nullptr && idle->kind == json::Value::Kind::Number && idle->number >= 60 && idle->number <= 1800) {
        out.idle_s = static_cast<std::uint32_t>(idle->number);
    }
    return out;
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

// The body of POST /api/v1/transmitter/stop: it takes the RF off and cancels any arming.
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

// The person signed in on the screen, as the sign in answers. The server limits what such a session may do.
struct Session {
    std::string token;
    std::string actor;
};

// The session of POST /api/auth/pin-login or /api/auth/login; empty when the server refused.
inline Session parse_session(std::string_view body) {
    Session session;
    const auto doc = json::parse(body);
    const json::Value* data = doc && doc->string_at("status") == "ok" ? doc->find("data") : nullptr;
    if (data == nullptr) {
        return session;
    }
    const std::string_view token = data->string_at("token");
    if (token.size() > 127 || token.find_first_of(" \r\n") != std::string_view::npos) {
        return session;
    }
    session.token = token;
    session.actor = data->string_at("actor");
    if (session.actor.empty()) {
        session.token.clear();
    }
    return session;
}

// What the screen says about signing in.
enum class AccountNote { None, Busy, Failed, Wait, Off, Saved };

inline AccountNote account_note(std::string_view body) {
    const auto doc = json::parse(body);
    const json::Value* error = doc ? doc->find("error") : nullptr;
    if (error == nullptr) {
        return AccountNote::Failed;
    }
    if (error->string_at("code") == "RATE_LIMITED") {
        return AccountNote::Wait;
    }
    const json::Value* details = error->find("details");
    return details != nullptr && details->string_at("reason") == "panel_pin_off" ? AccountNote::Off : AccountNote::Failed;
}

// A PIN of the server: 6 to 12 digits.
inline bool valid_pin(std::string_view value) {
    return value.size() >= 6 && value.size() <= 12 && value.find_first_not_of("0123456789") == std::string_view::npos;
}

inline std::string pin_login_body(std::string_view user, std::string_view pin) {
    return "{\"user\":" + json::quote(user) + ",\"pin\":" + json::quote(pin) + "}";
}

// `code` is the one-time code of a person with two-step sign in; empty for the others.
inline std::string password_login_body(std::string_view user, std::string_view password, std::string_view code = {}) {
    return "{\"user\":" + json::quote(user) + ",\"password\":" + json::quote(password) +
           (code.empty() ? std::string() : ",\"code\":" + json::quote(code)) + "}";
}

inline std::string set_pin_body(std::string_view password, std::string_view pin) {
    return "{\"password\":" + json::quote(password) + ",\"pin\":" + json::quote(pin) + "}";
}

// The body of POST /api/v1/programs/{id}/source: which source feeds a station. Sent only after a person confirmed it.
inline std::string source_command(std::string_view command_id, std::string_view actor, std::string_view time,
                                  std::string_view program, std::string_view source) {
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) + ",\"target\":" +
           json::quote(program) + ",\"action\":\"programs.source\",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) +
           ",\"parameters\":{\"source\":" + json::quote(source) + "}}";
}

// An identifier that may be part of a path of the server.
inline bool path_word(std::string_view id) {
    return !id.empty() && id.size() <= 64 &&
           id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") == std::string_view::npos;
}

// The alarm takes the place of {}.
constexpr const char* kAcknowledgeRoute = "/api/v1/alarms/{}/acknowledge";

// An order of a person signed in, sent only after they asked for it on the screen.
enum class OrderKind { Arm, Activate, Acknowledge, ClearFault };

struct Order {
    OrderKind kind = OrderKind::Arm;
    std::string id;     // Arm: the start of the server; Activate: the arming; the others: the alarm
    std::string extra;  // Arm: ANTENNA or LOAD; Activate: the digest of the summary that was shown
    long long generation = -1;  // Arm: the configuration the person saw
};

// Where it is sent; empty when the order is not whole, and nothing is sent then.
inline std::string order_path(const Order& order) {
    switch (order.kind) {
        case OrderKind::Arm:
            return !order.id.empty() && order.generation >= 0 && (order.extra == "ANTENNA" || order.extra == "LOAD")
                       ? "/api/v1/transmitter/arm-request"
                       : "";
        case OrderKind::Activate:
            return !order.id.empty() && !order.extra.empty() ? "/api/v1/transmitter/activate-request" : "";
        case OrderKind::Acknowledge: {
            if (!path_word(order.id)) {
                return {};
            }
            std::string path = kAcknowledgeRoute;
            return path.replace(path.find("{}"), 2, order.id);
        }
        case OrderKind::ClearFault: return path_word(order.id) ? "/api/v1/maintenance/clear-fault" : "";
    }
    return {};
}

inline std::string order_body(const Order& order, std::string_view command_id, std::string_view actor, std::string_view time) {
    std::string target = "transmitter";
    std::string action = "transmitter.arm";
    std::string parameters;
    switch (order.kind) {
        case OrderKind::Arm:
            parameters = "{\"config_generation\":" + std::to_string(order.generation) + ",\"boot_id\":" + json::quote(order.id) +
                         ",\"destination\":" + json::quote(order.extra) + "}";
            break;
        case OrderKind::Activate:
            action = "transmitter.activate";
            parameters = "{\"arm_id\":" + json::quote(order.id) + ",\"summary_digest\":" + json::quote(order.extra) + "}";
            break;
        case OrderKind::Acknowledge:
            target = order.id;
            action = "alarm.acknowledge";
            break;
        case OrderKind::ClearFault:
            target = order.id;
            action = "fault.clear";
            parameters = "{\"alarm_id\":" + json::quote(order.id) + "}";
            break;
    }
    return "{\"command_id\":" + json::quote(command_id) + ",\"actor\":" + json::quote(actor) + ",\"target\":" +
           json::quote(target) + ",\"action\":" + json::quote(action) + ",\"timestamp_utc\":" +
           json::quote(time.empty() ? std::string_view("1970-01-01T00:00:00Z") : time) +
           (parameters.empty() ? std::string() : ",\"parameters\":" + parameters) + "}";
}

}  // namespace synwave::hmi
