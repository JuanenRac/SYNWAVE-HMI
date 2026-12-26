// =============================================================================
// SYNWAVE - core/streams.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The DAB/DAB+ multiplex of streaming stations as SYNWAVE-SERVER reports it (GET /api/stations and, for the meters,
// GET /api/stations/levels), and the bodies of the orders that change it. What the server does not report stays empty:
// a station without audio has no level, not a level of zero.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "dab_network.hpp"
#include "detail.hpp"
#include "screen_text.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxStations = 32;  // of one multiplex: the design load
constexpr std::size_t kMaxStationAlarms = 8;
constexpr float kMeterFloor = -60.0f;  // dBFS, the empty end of a meter

struct StationAlarm {
    std::string code;
    bool critical = false;
    bool operator==(const StationAlarm& o) const { return code == o.code && critical == o.critical; }
};

struct StreamStation {
    std::string label, short_label, sid, url, backup_url, text, codec;
    int bitrate = -1, protection = -1, genre = -1, language = -1;
    std::optional<float> hold_left, hold_right;  // dBFS
    bool clip_left = false, clip_right = false;
    int capacity_units = -1;  // of its sub-channel, as the station service counts them
    int id = -1;
    std::string name;
    std::string channel_mode;  // empty when the service does not say it
    std::string external_encoder;  // "zmq|tcp|udp:ADDRESS:PORT" of an encoder of the user; empty: none
    std::string encoder;           // asked for: "synwave", "odr" or empty (the one of the service)
    std::string encoder_in_use;    // what codes it now; empty when the service does not say
    std::string leveller;          // asked for: "synwave", "loudnorm" or empty (the one of the multiplex)
    std::string leveller_in_use;   // what levels its loudness now; empty when the service does not say
    bool tls_verify = true;      // the certificate of its https addresses has to be good
    std::string tls;             // none, verified, address_only (HLS) or off; empty when the service does not say
    bool certificate_refused = false;  // of the stream under test
    std::string mux_input;     // state of its input in the multiplexer, empty without one
    std::string on_air;  // main, backup, file, silence, external or off
    std::string title;   // what the stream says it plays
    bool enabled = true;
    std::optional<float> peak_left, peak_right, rms_left, rms_right;  // dBFS
    std::vector<StationAlarm> alarms;
};

struct SavedMultiplex {
    std::string name;
    int stations = 0;
    int used_cu = 0;
};

constexpr std::size_t kMaxSaved = 50;

// The functions of the multiplex editor the server can turn off (`switches` of GET /api/stations); all on when it
// does not say. The order is the one of kStationSwitches.
struct StationSwitches {
    bool edit = true, ensemble = true, order = true, setups = true, output = true, preview = true, listen = true,
         monitor = true, levels = true, network = true;
    bool operator==(const StationSwitches& o) const {
        return edit == o.edit && ensemble == o.ensemble && order == o.order && setups == o.setups && output == o.output &&
               preview == o.preview && listen == o.listen && monitor == o.monitor && levels == o.levels && network == o.network;
    }
};

struct StationSwitch {
    const char* key;
    bool StationSwitches::*on;
    Text name;
};
inline constexpr StationSwitch kStationSwitches[] = {
    {"edit", &StationSwitches::edit, Text::mx_sw_edit},          {"ensemble", &StationSwitches::ensemble, Text::mx_edit_name},
    {"order", &StationSwitches::order, Text::mx_sw_order},       {"setups", &StationSwitches::setups, Text::mx_saved_list},
    {"output", &StationSwitches::output, Text::mx_start},        {"preview", &StationSwitches::preview, Text::mx_check},
    {"listen", &StationSwitches::listen, Text::mx_sw_listen},    {"monitor", &StationSwitches::monitor, Text::mx_sw_monitor},
    {"levels", &StationSwitches::levels, Text::mx_sw_levels},     {"network", &StationSwitches::network, Text::dn_title}};

struct StreamsView {
    StationSwitches switches;
    // the channel modes the station service takes, per codec; empty: it takes none and none is sent
    std::vector<std::string> modes_dabplus, modes_dab;
    // how an external encoder can reach the multiplexer (zmq, tcp, udp); empty: the service takes none
    std::vector<std::string> external_inputs;
    std::vector<std::string> encoders;  // installed ones a station can ask for; empty: the service offers no choice
    // the loudness leveller of the multiplex ("" the one of the service); nothing when the service has no choice
    std::optional<std::string> leveller;
    bool leveller_synwave = true, leveller_loudnorm = true;  // false: the service says it cannot run
    std::optional<NetSettings> network;  // of this multiplex; nothing when the service does not report it
    // where ETI and EDI go, as "name value"; empty when the service does not say
    std::vector<std::string> outputs;
    bool editable = false;  // the station service takes changes of the whole multiplex
    bool output = true;     // the multiplexer is asked to run
    std::string ensemble_short, eid, ecc;
    std::string setup;  // the saved multiplex in use, empty without one
    bool modified = true;
    std::vector<SavedMultiplex> saved;
    bool loaded = false;   // the server answered
    bool enabled = false;  // it has a station service
    std::string block;     // the DAB block of the multiplex
    std::string ensemble;  // its label
    std::string chain;     // state of the multiplexer, empty when not said
    int used_cu = -1;
    int total_cu = -1;
    std::vector<StationAlarm> alarms;  // of the multiplex itself, not of one station
    std::vector<StreamStation> stations;
    // a stream being checked before it is part of the multiplex: what is heard of it, for a short while
    std::optional<StreamStation> preview;
    bool tls_switch = false;  // stations take tls_verify
};

// The name of an encoder; an unknown one only as it came.
inline std::string encoder_name(std::string_view kind) {
    if (kind == "synwave") return "SYNWAVE-ENCODER";
    if (kind == "odr") return "ODR-AudioEnc";
    return std::string(kind);
}

constexpr const char* kLevellers[] = {"synwave", "loudnorm"};

// The name of a loudness leveller in the language of the screen; an unknown one only as it came.
inline std::string leveller_name(std::string_view kind, int language) {
    if (kind == "synwave") return text(Text::lv_synwave, language);
    if (kind == "loudnorm") return "FFmpeg loudnorm";
    return std::string(kind);
}

// The words of the screen for the input of a station in the multiplexer; Text::count: shown as the server writes it.
inline Text mux_input_text(std::string_view state) {
    if (state == "ok") return Text::mx_in_ok;
    if (state == "stale") return Text::mx_in_stale;
    if (state == "buffering") return Text::mx_in_buffering;
    if (state == "silent") return Text::mx_in_silent;
    return Text::count;
}

// The words of the screen for a channel mode; Text::count for one it does not know, which is not offered.
inline Text channel_mode_text(std::string_view mode) {
    if (mode == "stereo") return Text::mx_cm_stereo;
    if (mode == "mono") return Text::mx_cm_mono;
    if (mode == "joint_stereo") return Text::mx_cm_joint;
    if (mode == "dual_mono") return Text::mx_cm_dual;
    if (mode == "parametric_stereo") return Text::mx_cm_ps;
    return Text::count;
}

// The words of the screen for where a station takes its audio from; Text::count for one it does not know.
inline Text source_text(std::string_view on_air) {
    if (on_air == "main") return Text::st_main;
    if (on_air == "backup") return Text::st_backup;
    if (on_air == "file") return Text::st_file;
    if (on_air == "silence") return Text::w_silence;
    if (on_air == "external") return Text::mx_f_external;
    if (on_air == "off") return Text::st_off;
    return Text::count;
}

// The words of the screen for an alarm of a station; Text::count: its code is shown as the server writes it.
inline Text station_alarm_text(std::string_view code) {
    if (code == "SILENCE") return Text::w_silence;
    if (code == "BACKUP") return Text::st_backup;
    if (code == "FILE") return Text::st_file;
    if (code == "DEAD_AIR") return Text::al_dead_air;
    if (code == "ENCODER") return Text::al_encoder;
    if (code == "MUX_INPUT") return Text::al_mux_input;
    if (code == "CHAIN") return Text::al_chain;
    if (code == "ZMQ_OFF") return Text::al_zmq_off;
    if (code == "PORT_TAKEN") return Text::al_port_taken;
    if (code == "CERTIFICATE") return Text::al_certificate;
    if (code == "LEVELLER_FALLBACK") return Text::al_leveller;
    return Text::count;
}

// The words of the screen for the state of the multiplexer; Text::count for one it does not know, which is shown as
// the server writes it.
inline Text chain_text(std::string_view state) {
    if (state == "starting") return Text::mux_starting;
    if (state == "running") return Text::mux_running;
    if (state == "degraded") return Text::mux_degraded;
    if (state == "stopped") return Text::mux_stopped;
    return Text::count;
}

// Where the meter stands for a level in dBFS, from 0 (the floor, or no level) to 100 (full scale).
inline int meter_of(const std::optional<float>& level) {
    if (!level) {
        return 0;
    }
    return static_cast<int>(std::lround((std::clamp(*level, kMeterFloor, 0.0f) - kMeterFloor) * 100 / -kMeterFloor));
}

namespace detail {

inline std::optional<float> level_of(const json::Value* levels, std::string_view key) {
    const json::Value* value = member(levels, key, json::Value::Kind::Number);
    if (value == nullptr || !std::isfinite(value->number)) {
        return std::nullopt;
    }
    return static_cast<float>(std::clamp(value->number, -200.0, 20.0));
}

inline int count_of(const json::Value* object, std::string_view key) {
    const json::Value* value = member(object, key, json::Value::Kind::Number);
    return value != nullptr && value->number >= 0 && value->number <= 100000 ? static_cast<int>(value->number) : -1;
}

inline void levels_into(const json::Value& item, StreamStation& station) {
    const json::Value* levels = member(&item, "levels", json::Value::Kind::Object);
    station.peak_left = level_of(levels, "peak_l");
    station.peak_right = level_of(levels, "peak_r");
    station.rms_left = level_of(levels, "rms_l");
    station.rms_right = level_of(levels, "rms_r");
    station.hold_left = level_of(levels, "hold_l");
    station.hold_right = level_of(levels, "hold_r");
    station.clip_left = flag_of(levels, "clip_l") == Flag::Yes;
    station.clip_right = flag_of(levels, "clip_r") == Flag::Yes;
}

inline StationAlarm station_alarm(const json::Value& item) {
    return {shown_text(item.string_at("code"), 24), item.string_at("severity") == "critical"};
}

}  // namespace detail

inline StreamsView parse_streams(std::string_view body) {
    using Kind = json::Value::Kind;
    StreamsView out;
    const auto doc = json::parse(body);
    const json::Value* data = detail::data_of(doc);
    if (data == nullptr || detail::member(data, "enabled", Kind::Boolean) == nullptr) {
        return out;
    }
    out.enabled = detail::flag_of(data, "enabled") == Flag::Yes;
    const json::Value* report = detail::member(data, "report", Kind::Object);
    if (const json::Value* switches = detail::member(data, "switches", Kind::Object)) {
        const auto on = [switches](std::string_view key) { return detail::flag_of(switches, key) != Flag::No; };
        for (const StationSwitch& one : kStationSwitches) {
            out.switches.*one.on = on(one.key);
        }
    }
    if (const json::Value* modes = detail::member(report, "channel_modes", Kind::Object)) {
        const auto read = [modes](std::string_view codec, std::vector<std::string>& into) {
            if (const json::Value* list = detail::member(modes, codec, Kind::Array)) {
                for (const json::Value& mode : list->items) {
                    if (mode.kind == Kind::String && channel_mode_text(mode.text) != Text::count && into.size() < 5) {
                        into.push_back(mode.text);
                    }
                }
            }
        };
        read("dab+", out.modes_dabplus);
        read("dab", out.modes_dab);
    }
    out.tls_switch = detail::flag_of(report, "tls_switch") == Flag::Yes;
    if (const json::Value* inputs = detail::member(report, "external_inputs", Kind::Array)) {
        for (const json::Value& kind : inputs->items) {
            if (kind.kind == Kind::String && (kind.text == "zmq" || kind.text == "tcp" || kind.text == "udp") && out.external_inputs.size() < 3) {
                out.external_inputs.push_back(kind.text);
            }
        }
    }
    out.network = parse_net(detail::member(report, "network", Kind::Object));
    if (const json::Value* outputs = detail::member(report, "outputs", Kind::Object)) {
        for (const auto& [key, name] : {std::pair<const char*, const char*>{"eti_file", "ETI"}, {"eti_tcp_listen", "ETI TCP"},
                                        {"edi_file", "EDI"}, {"edi_tcp_listen", "EDI TCP"}, {"edi_udp", "EDI UDP"}}) {
            const std::string where = shown_text(outputs->string_at(key), 80);
            if (!where.empty()) {
                out.outputs.push_back(std::string(name) + "  " + where);
            }
        }
    }
    if (!out.enabled) {
        out.loaded = true;
        return out;
    }
    const json::Value* list = detail::member(report, "stations", Kind::Array);
    if (list == nullptr) {
        return out;  // enabled and no report: not an answer to show
    }
    out.loaded = true;
    out.block = shown_text(report->string_at("channel"), 8);
    if (const json::Value* ensemble = detail::member(report, "ensemble", Kind::Object)) {
        out.ensemble = shown_text(ensemble->string_at("label"), 32);
        out.ensemble_short = shown_text(ensemble->string_at("short_label"), 16);
        out.eid = shown_text(ensemble->string_at("id"), 8);
        out.ecc = shown_text(ensemble->string_at("ecc"), 4);
    }
    out.editable = detail::member(report, "output", Kind::Boolean) != nullptr;
    out.output = detail::flag_of(report, "output") != Flag::No;
    if (const json::Value* setup = detail::member(report, "setup", Kind::Object)) {
        out.setup = shown_text(setup->string_at("name"), 32);
        out.modified = detail::flag_of(setup, "modified") != Flag::No;
    }
    if (const json::Value* saved = detail::member(report, "setups", Kind::Array)) {
        for (const json::Value& item : saved->items) {
            if (out.saved.size() < kMaxSaved && item.kind == Kind::Object) {
                out.saved.push_back({shown_text(item.string_at("name"), 32), detail::count_of(&item, "stations"), detail::count_of(&item, "used_cu")});
            }
        }
    }
    if (const json::Value* chain = detail::member(report, "chain", Kind::Object)) {
        out.chain = shown_text(chain->string_at("state"), 24);
    }
    const json::Value* capacity = detail::member(report, "capacity", Kind::Object);
    out.used_cu = detail::count_of(capacity, "used");
    out.total_cu = detail::count_of(capacity, "total");
    if (const json::Value* alarms = detail::member(report, "alarms", Kind::Array)) {
        for (const json::Value& item : alarms->items) {
            // the alarms of one station are listed with that station
            if (detail::member(&item, "station", Kind::Number) == nullptr && out.alarms.size() < kMaxStationAlarms) {
                out.alarms.push_back(detail::station_alarm(item));
            }
        }
    }
    if (const json::Value* installed = detail::member(report, "encoders", Kind::Object)) {
        for (const char* name : {"synwave", "odr"}) {
            if (detail::flag_of(installed, name) == Flag::Yes) {
                out.encoders.emplace_back(name);
            }
        }
    }
    if (const json::Value* general = detail::member(report, "leveller", Kind::String)) {
        out.leveller = shown_text(general->text, 16);
    }
    if (const json::Value* can = detail::member(report, "levellers", Kind::Object)) {
        out.leveller_synwave = detail::flag_of(can, "synwave") != Flag::No;
        out.leveller_loudnorm = detail::flag_of(can, "loudnorm") != Flag::No;
    }
    for (const json::Value& item : list->items) {
        if (out.stations.size() >= kMaxStations || item.kind != Kind::Object) {
            continue;
        }
        StreamStation station;
        station.id = detail::count_of(&item, "id");
        station.name = shown_text(item.string_at("name"), 64);
        station.on_air = shown_text(item.string_at("on_air"), 16);
        station.title = shown_text(item.string_at("title"), 96);
        station.enabled = detail::flag_of(&item, "enabled") != Flag::No;
        detail::levels_into(item, station);
        // what the editor starts from, kept whole: it is sent back only when changed
        station.label = shown_text(item.string_at("label"), 16);
        station.short_label = shown_text(item.string_at("short_label"), 8);
        station.sid = shown_text(item.string_at("sid"), 4);
        station.url = std::string(item.string_at("url").substr(0, 500));
        station.backup_url = std::string(item.string_at("backup_url").substr(0, 500));
        station.text = std::string(item.string_at("text").substr(0, 128));
        station.codec = shown_text(item.string_at("codec"), 8);
        station.channel_mode = shown_text(item.string_at("channel_mode"), 24);
        station.mux_input = shown_text(item.string_at("mux_input"), 24);
        station.external_encoder = shown_text(item.string_at("external_encoder"), 40);
        station.encoder = shown_text(item.string_at("encoder"), 16);
        station.encoder_in_use = shown_text(item.string_at("encoder_in_use"), 16);
        station.leveller = shown_text(item.string_at("leveller"), 16);
        station.leveller_in_use = shown_text(item.string_at("leveller_in_use"), 16);
        station.tls_verify = detail::flag_of(&item, "tls_verify") != Flag::No;
        station.tls = shown_text(item.string_at("tls"), 16);
        station.bitrate = detail::count_of(&item, "bitrate_kbps");
        station.protection = detail::count_of(&item, "protection");
        station.capacity_units = detail::count_of(&item, "capacity_units");
        station.genre = detail::count_of(&item, "genre");
        station.language = detail::count_of(&item, "language");
        if (const json::Value* alarms = detail::member(&item, "alarms", Kind::Array)) {
            for (const json::Value& alarm : alarms->items) {
                if (station.alarms.size() < kMaxStationAlarms) {
                    station.alarms.push_back(detail::station_alarm(alarm));
                }
            }
        }
        out.stations.push_back(std::move(station));
    }
    return out;
}

// The levels of an answer of GET /api/stations/levels put into the stations shown; a station the answer does not name
// is left with no level. False when it is not such an answer, and then nothing is shown as measured.
inline bool apply_levels(std::string_view body, StreamsView& view) {
    using Kind = json::Value::Kind;
    const auto doc = json::parse(body);
    const json::Value* list = detail::member(detail::member(detail::data_of(doc), "report", Kind::Object), "stations", Kind::Array);
    for (StreamStation& station : view.stations) {
        const json::Value* found = nullptr;
        for (std::size_t i = 0; list != nullptr && i < list->items.size(); ++i) {
            if (detail::count_of(&list->items[i], "id") == station.id) {
                found = &list->items[i];
            }
        }
        if (found == nullptr) {
            station.peak_left = station.peak_right = station.rms_left = station.rms_right = station.hold_left = station.hold_right = std::nullopt;
            station.clip_left = station.clip_right = false;
        } else {
            detail::levels_into(*found, station);
        }
    }
    view.preview.reset();
    const json::Value* report = detail::member(detail::data_of(doc), "report", Kind::Object);
    if (const json::Value* heard = detail::member(report, "preview", Kind::Object)) {
        StreamStation preview;
        preview.url = std::string(heard->string_at("url").substr(0, 500));
        preview.on_air = shown_text(heard->string_at("on_air"), 16);
        preview.title = shown_text(heard->string_at("title"), 96);
        preview.tls = shown_text(heard->string_at("tls"), 16);
        preview.certificate_refused = detail::flag_of(heard, "certificate_refused") == Flag::Yes;
        detail::levels_into(*heard, preview);
        view.preview = std::move(preview);
    }
    return list != nullptr;
}

// Why an order was refused: the code and the field the station service gives, else the code of the server.
struct Refusal {
    bool done = false;
    std::string code, field;
};

inline Refusal parse_refusal(std::string_view body) {
    using Kind = json::Value::Kind;
    Refusal out;
    const auto doc = json::parse(body);
    if (!doc) {
        return out;
    }
    if (doc->string_at("status") == "ok") {
        out.done = true;
        return out;
    }
    const json::Value* error = doc->find("error");
    if (error == nullptr) {
        return out;
    }
    out.code = shown_text(error->string_at("code"), 40);
    if (const json::Value* details = detail::member(error, "details", Kind::Object)) {
        if (!details->string_at("code").empty()) {
            out.code = shown_text(details->string_at("code"), 40);
        }
        out.field = shown_text(details->string_at("field"), 40);
        if (details->string_at("reason") == "feature_off") {
            out.code = "feature_off";
        }
    }
    return out;
}

// An order that changes the multiplex goes to one of these paths.
inline bool stations_path(std::string_view path) {
    constexpr std::string_view base = "/api/stations";
    return path.substr(0, base.size()) == base && path.find_first_of(" ?#\r\n") == std::string_view::npos && path.find("..") == std::string_view::npos;
}

}  // namespace synwave::hmi
