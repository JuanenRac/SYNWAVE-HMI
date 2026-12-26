// =============================================================================
// SYNWAVE - core/extras.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Three readings of the server beside /api/v1: the EDI reception and its switches (/api/reception), the level
// calibration of the RF analyzer (/api/analyzer/calibration) and the programs of the server (/api/mux-status).
// Reception only: nothing here reaches a transmitter.
#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace synwave::hmi {

constexpr const char* kReceptionSwitchPath = "/api/reception/switch";
constexpr const char* kCalibrationPath = "/api/analyzer/calibration";
constexpr std::size_t kMaxReceived = 24;
constexpr std::size_t kMaxProfiles = 8;
constexpr std::size_t kMaxServices = 16;

struct ReceivedService {
    std::string sid;
    std::string label;
    std::string what;  // codec and bit rate
    bool selected = false;
    bool sending = false;
    std::string problem;
};

struct ReceptionView {
    bool enabled = false;  // the server has a reception set up
    std::string link;      // off, ok, unreachable, refused or invalid
    std::string status;    // waiting, receiving or silent
    std::string ensemble;  // label and identifier
    long long frames = -1;
    bool control = false;  // its switches may be moved
    bool multicast = false, announce = false, read_labels = false, pcm = false;
    std::vector<ReceivedService> services;
};

struct CalibrationView {
    bool loaded = false;
    bool enabled = false;
    std::string profile;  // in use; empty: none
    std::vector<std::string> profiles;
};

struct ProgramState {
    std::string unit;
    bool running = false;
    bool known = false;
    double memory_mb = -1;
    double cpu_percent = -1;
};

struct ProgramsView {
    bool loaded = false;
    std::vector<ProgramState> units;
};

// How much of the RDS editor is shown: the profiles of the server (preference rds_profile); "rds2" is "complete" with the plan of
// the RDS2 carriers. They grant nothing.
constexpr const char* kPreferencesPath = "/api/v1/preferences";
constexpr const char* kRdsProfiles[5] = {"basic", "intermediate", "advanced", "complete", "rds2"};
constexpr int kRdsProfileCount = 5;
constexpr int kRds2Profile = 4;

// The tabs of the RDS page: 0 data, 1 station name, 2 messages, 3 timetable, 4 sources, 5 RDS2.
inline bool rds_tab_shown(int profile, std::size_t tab) {
    if (tab == 5) return profile == kRds2Profile;
    return tab == 0 || (tab <= 2 ? profile >= 1 : profile >= 2);
}

inline std::string rds_profile_command(const std::string& command_id, const std::string& actor, const std::string& time, int profile) {
    if (profile < 0 || profile >= kRdsProfileCount) {
        return {};
    }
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
    return "{\"command_id\":\"" + command_id + "\",\"actor\":\"" + quoted +
           "\",\"target\":\"preferences\",\"action\":\"preferences.write\",\"timestamp_utc\":\"" +
           (time.empty() ? std::string("1970-01-01T00:00:00Z") : time) + "\",\"parameters\":{\"changes\":{\"rds_profile\":\"" +
           kRdsProfiles[profile] + "\"}}}";
}

namespace extras {

// Words of the server as shown: no control characters, no longer than `most` (cut between characters).
inline std::string words(const json::Value* object, std::string_view key, std::size_t most = 48) {
    const json::Value* value = object == nullptr ? nullptr : object->find(key);
    std::string out;
    if (value == nullptr || value->kind != json::Value::Kind::String) {
        return out;
    }
    for (const char c : value->text) {
        out.push_back(static_cast<unsigned char>(c) < 0x20 || c == 0x7f ? ' ' : c);
    }
    if (out.size() > most) {
        std::size_t at = most;
        while (at > 0 && (static_cast<unsigned char>(out[at]) & 0xc0) == 0x80) {
            --at;
        }
        out.resize(at);
    }
    return out;
}

inline const json::Value* child(const json::Value* object, std::string_view key, json::Value::Kind kind) {
    const json::Value* value = object == nullptr ? nullptr : object->find(key);
    return value != nullptr && value->kind == kind ? value : nullptr;
}

inline bool yes(const json::Value* object, std::string_view key) {
    const json::Value* value = child(object, key, json::Value::Kind::Boolean);
    return value != nullptr && value->boolean;
}

inline double number(const json::Value* object, std::string_view key) {
    const json::Value* value = child(object, key, json::Value::Kind::Number);
    return value != nullptr && value->number >= 0 && value->number < 1e15 ? value->number : -1;
}

inline const json::Value* data_of(const std::optional<json::Value>& doc) {
    return doc && doc->string_at("status") == "ok" ? child(&*doc, "data", json::Value::Kind::Object) : nullptr;
}

}  // namespace extras

inline ReceptionView parse_reception(std::string_view body) {
    using Kind = json::Value::Kind;
    using namespace extras;
    ReceptionView out;
    const auto doc = json::parse(body);
    const json::Value* data = data_of(doc);
    if (data == nullptr) {
        return out;
    }
    out.enabled = yes(data, "enabled");
    out.link = words(data, "link", 16);
    const json::Value* reading = child(data, "reading", Kind::Object);
    if (reading == nullptr) {
        return out;
    }
    out.status = words(reading, "status", 16);
    out.frames = static_cast<long long>(number(reading, "frames"));
    out.control = yes(reading, "control");
    const json::Value* ensemble = child(reading, "ensemble", Kind::Object);
    out.ensemble = words(ensemble, "label", 32);
    if (const double eid = number(ensemble, "eid"); eid >= 0 && eid <= 0xffff) {
        char hex[8];
        std::snprintf(hex, sizeof hex, "%04X", static_cast<unsigned>(eid));
        out.ensemble += (out.ensemble.empty() ? "" : "  ") + std::string(hex);
    }
    const json::Value* switches = child(reading, "switches", Kind::Object);
    out.multicast = yes(switches, "multicast");
    out.announce = yes(switches, "announce");
    out.read_labels = yes(switches, "read_labels");
    out.pcm = words(switches, "format", 8) == "pcm";
    if (const json::Value* services = child(reading, "services", Kind::Array)) {
        for (const json::Value& item : services->items) {
            ReceivedService service;
            service.sid = words(&item, "sid", 16);
            if (service.sid.empty() || out.services.size() >= kMaxReceived) {
                continue;
            }
            service.label = words(&item, "label", 32);
            service.what = words(&item, "codec", 16);
            if (const double rate = number(&item, "bitrate_kbps"); rate >= 0) {
                service.what += (service.what.empty() ? "" : "  ") + std::to_string(static_cast<int>(rate)) + " kbit/s";
            }
            service.selected = yes(&item, "selected");
            service.sending = yes(&item, "sending");
            service.problem = words(&item, "problem", 48);
            out.services.push_back(std::move(service));
        }
    }
    return out;
}

// The body of a switch of the reception; `sid` only with "send".
inline std::string reception_body(const char* name, bool on, const std::string& sid = {}) {
    std::string value = std::string_view(name) == "format" ? (on ? "\"pcm\"" : "\"coded\"") : (on ? "true" : "false");
    std::string body = std::string("{\"name\":\"") + name + "\",\"value\":" + value;
    if (!sid.empty()) {
        // an identifier of a service is letters and digits; anything else is not sent
        for (const char c : sid) {
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) {
                return {};
            }
        }
        body += ",\"sid\":\"" + sid + "\"";
    }
    return body + "}";
}

inline CalibrationView parse_calibration(std::string_view body) {
    using Kind = json::Value::Kind;
    using namespace extras;
    CalibrationView out;
    const auto doc = json::parse(body);
    const json::Value* view = child(data_of(doc), "calibration_profiles", Kind::Object);
    if (view == nullptr) {
        return out;
    }
    out.loaded = true;
    out.enabled = yes(view, "enabled");
    out.profile = words(view, "profile", 40);
    if (const json::Value* profiles = child(view, "profiles", Kind::Object)) {
        for (const auto& member : profiles->members) {
            if (out.profiles.size() < kMaxProfiles && member.first.size() <= 40) {
                out.profiles.push_back(member.first);
            }
        }
    }
    return out;
}

inline std::string calibration_enable_body(bool on) {
    return std::string("{\"action\":\"enable\",\"enabled\":") + (on ? "true" : "false") + "}";
}

// Which profile applies; empty: none.
inline std::string calibration_select_body(const std::string& name) {
    if (name.empty()) {
        return "{\"action\":\"select\",\"profile\":null}";
    }
    std::string body = "{\"action\":\"select\",\"profile\":\"";
    for (const char c : name) {
        if (static_cast<unsigned char>(c) < 0x20) {
            return {};
        }
        if (c == '"' || c == '\\') {
            body.push_back('\\');
        }
        body.push_back(c);
    }
    return body + "\"}";
}

// The profile the server keeps for who asks; -1 when it keeps none.
inline int parse_rds_profile(std::string_view body) {
    using namespace extras;
    const auto doc = json::parse(body);
    const std::string name = words(child(data_of(doc), "preferences", json::Value::Kind::Object), "rds_profile", 16);
    for (int i = 0; i < kRdsProfileCount; ++i) {
        if (name == kRdsProfiles[i]) {
            return i;
        }
    }
    return -1;
}

inline ProgramsView parse_programs(std::string_view body) {
    using Kind = json::Value::Kind;
    using namespace extras;
    ProgramsView out;
    const auto doc = json::parse(body);
    const json::Value* list = child(data_of(doc), "services", Kind::Array);
    if (list == nullptr) {
        return out;
    }
    out.loaded = true;
    for (const json::Value& item : list->items) {
        ProgramState unit;
        unit.unit = words(&item, "unit", 40);
        if (unit.unit.empty() || out.units.size() >= kMaxServices) {
            continue;
        }
        const std::string state = words(&item, "state", 16);
        unit.running = state == "running";
        unit.known = unit.running || state == "not_running";
        const double bytes = number(&item, "memory_bytes");
        unit.memory_mb = bytes < 0 ? -1 : bytes / 1048576.0;
        unit.cpu_percent = number(&item, "cpu_percent");
        out.units.push_back(std::move(unit));
    }
    return out;
}

}  // namespace synwave::hmi
