// =============================================================================
// SYNWAVE - core/wave.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The FM and DAB snapshots of SYNWAVE-SERVER (GET /api/v1/telemetry/fm and /dab, schemas fm-telemetry and
// dab-telemetry of SYNWAVE-CORE) as the lines the pages show. What a snapshot does not say is shown as a dash, never
// as 0 or as "no", and a channel that does not come from hardware is marked as simulated.
#pragma once

#include <algorithm>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "json.hpp"
#include "screen_text.hpp"

namespace synwave::hmi {

constexpr std::size_t kMaxChannels = 8;
constexpr std::size_t kMaxListed = 32;   // services or sub-channels of one multiplex
constexpr std::size_t kMaxPoints = 256;  // of the spectrum

// One line: its name (a text of the screen) and what the server said, in Latin letters; a yes or no is a Flag word.
struct WaveLine {
    Text name;
    std::string value;
    bool word = false;  // the value is Text::yes or Text::word_no
    bool yes = false;
    bool warn = false;
};

// A card: its title (a text of the screen) followed by what names this one, and its lines.
struct WaveCard {
    Text title;
    std::string of;
    std::vector<WaveLine> lines;
    // audio levels for the meters, left and right, in dBFS; absent: the server did not say
    std::optional<float> level[2] = {};
    std::optional<float> peak[2] = {};
    bool meters = false;
    std::string live_id = {};  // of the meter of the level stream that is this audio
};

struct FmChannel {
    int number = 0;
    bool hardware = false;
    std::string quality;
    std::vector<WaveCard> signal;
    std::vector<WaveCard> audio;
    std::vector<WaveCard> rds;
    std::vector<float> spectrum;  // dB, from start_hz every step_hz
    double start_hz = 0;
    double step_hz = 0;
};

struct DabChannel {
    int number = 0;
    bool hardware = false;
    std::string quality;
    std::vector<WaveCard> multiplex;
    std::vector<WaveCard> services;
    std::vector<WaveCard> outputs;
};

namespace wave {

using Kind = json::Value::Kind;

inline const json::Value* at(const json::Value* object, std::string_view key) {
    return object != nullptr && object->kind == Kind::Object ? object->find(key) : nullptr;
}

// Text of the server, cut without breaking a letter and without control characters.
inline std::string clean(std::string_view text, std::size_t limit = 96) {
    std::size_t end = std::min(text.size(), limit);
    while (end < text.size() && end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
        --end;
    }
    std::string out(text.substr(0, end));
    for (char& c : out) {
        if (static_cast<unsigned char>(c) < 0x20) {
            c = ' ';
        }
    }
    return out;
}

inline std::string number(double value, int decimals) {
    if (!(value >= -1e15 && value <= 1e15)) {
        return "-";
    }
    char text[32];
    std::snprintf(text, sizeof text, "%.*f", decimals, value);
    return text;
}

// A member as it is written: a number with its decimals and unit, a text, or a dash.
inline std::string said(const json::Value* object, std::string_view key, int decimals = 0, std::string_view unit = {}) {
    const json::Value* value = at(object, key);
    if (value == nullptr) {
        return "-";
    }
    std::string out;
    if (value->kind == Kind::Number) {
        out = number(value->number, decimals);
    } else if (value->kind == Kind::String && !value->text.empty()) {
        out = clean(value->text);
    } else {
        return "-";
    }
    if (!unit.empty() && out != "-") {
        out += " " + std::string(unit);
    }
    return out;
}

inline std::string mhz(const json::Value* object, std::string_view key) {
    const json::Value* value = at(object, key);
    return value != nullptr && value->kind == Kind::Number ? number(value->number / 1e6, 3) + " MHz" : std::string("-");
}

inline WaveLine line(Text name, std::string value) { return {name, std::move(value)}; }

// A yes or no of the server; unknown is a dash. `bad` says which of the two is worth a warning.
inline WaveLine flag(Text name, const json::Value* object, std::string_view key, std::optional<bool> bad = std::nullopt) {
    const json::Value* value = at(object, key);
    if (value == nullptr || value->kind != Kind::Boolean) {
        return {name, "-"};
    }
    return {name, {}, true, value->boolean, bad.has_value() && *bad == value->boolean};
}

// A count of errors: more than none is a warning.
inline WaveLine errors(Text name, const json::Value* object, std::string_view key) {
    const json::Value* value = at(object, key);
    WaveLine out = line(name, said(object, key));
    out.warn = value != nullptr && value->kind == Kind::Number && value->number > 0;
    return out;
}

inline std::string both(const json::Value* object, std::string_view left, std::string_view right, std::string_view unit) {
    const std::string l = said(object, left, 1);
    const std::string r = said(object, right, 1);
    return l == "-" && r == "-" ? std::string("-") : l + " / " + r + " " + std::string(unit);
}

// The levels of an input or a service, for the meters. A side the server does not say stays without a number.
inline void meters(WaveCard& card, const json::Value* object) {
    constexpr const char* kLevel[2] = {"level_left_dbfs", "level_right_dbfs"};
    constexpr const char* kPeak[2] = {"peak_left_dbfs", "peak_right_dbfs"};
    for (int side = 0; side < 2; ++side) {
        const json::Value* level = at(object, kLevel[side]);
        const json::Value* peak = at(object, kPeak[side]);
        if (level != nullptr && level->kind == Kind::Number) {
            card.level[side] = static_cast<float>(level->number);
        }
        if (peak != nullptr && peak->kind == Kind::Number) {
            card.peak[side] = static_cast<float>(peak->number);
        }
        card.meters = card.meters || card.level[side].has_value() || card.peak[side].has_value();
    }
}

inline const std::vector<json::Value>* channel_list(const std::optional<json::Value>& doc) {
    if (!doc || doc->string_at("status") != "ok") {
        return nullptr;
    }
    const json::Value* list = at(at(&*doc, "data"), "channels");
    return list != nullptr && list->kind == Kind::Array ? &list->items : nullptr;
}

inline int channel_number(const json::Value& item) {
    const json::Value* value = at(&item, "channel");
    return value != nullptr && value->kind == Kind::Number && value->number >= 1 && value->number <= 8
               ? static_cast<int>(value->number)
               : 0;
}

}  // namespace wave

inline std::vector<FmChannel> parse_fm(std::string_view body) {
    using namespace wave;
    std::vector<FmChannel> out;
    const auto doc = json::parse(body);
    const auto* list = channel_list(doc);
    if (list == nullptr) {
        return out;
    }
    for (const json::Value& item : *list) {
        FmChannel c;
        c.number = channel_number(item);
        if (c.number == 0 || out.size() >= kMaxChannels) {
            continue;
        }
        c.hardware = item.string_at("origin") == "HARDWARE";
        c.quality = clean(item.string_at("quality"), 24);
        const json::Value* input = at(&item, "input");
        const json::Value* processing = at(&item, "processing");
        const json::Value* mpx = at(&item, "mpx");
        const json::Value* rds = at(&item, "rds");
        c.signal.push_back({Text::readings, {},
                            {line(Text::w_frequency, mhz(&item, "frequency_hz")), flag(Text::w_on_air, &item, "on_air"),
                             line(Text::preemph, said(processing, "preemphasis_us", 0, "us")),
                             flag(Text::w_stereo, processing, "stereo"), flag(Text::w_limiter, processing, "limiter"),
                             line(Text::w_deviation, said(mpx, "deviation_peak_hz", 0, "Hz")),
                             line(Text::w_mpx_power, said(mpx, "power_dbr", 1, "dBr")),
                             line(Text::w_pilot_deviation, said(mpx, "pilot_deviation_hz", 0, "Hz")),
                             line(Text::w_pilot_frequency, said(mpx, "pilot_frequency_hz", 0, "Hz")),
                             line(Text::w_rds_deviation, said(mpx, "rds_deviation_hz", 0, "Hz"))}});
        c.audio.push_back({Text::audio_in, {},
                           {line(Text::w_source, said(input, "source")),
                            line(Text::w_levels, both(input, "level_left_dbfs", "level_right_dbfs", "dBFS")),
                            line(Text::w_peaks, both(input, "peak_left_dbfs", "peak_right_dbfs", "dBFS")),
                            flag(Text::w_silence, input, "silence", true)}});
        meters(c.audio.back(), input);
        c.audio.back().live_id = "fm:" + std::to_string(c.number) + ":audio";
        std::string alternatives;
        const json::Value* af = at(rds, "af_hz");
        if (af != nullptr && af->kind == Kind::Array) {
            for (const json::Value& hz : af->items) {
                if (hz.kind == Kind::Number && alternatives.size() < 200) {
                    alternatives += (alternatives.empty() ? "" : "  ") + wave::number(hz.number / 1e6, 1);
                }
            }
        }
        c.rds.push_back({Text::nav_rds, {},
                         {flag(Text::rds_on, rds, "enabled"), line(Text::rds_ps, said(rds, "ps")),
                          line(Text::rds_rt, said(rds, "rt")), line(Text::rds_pi, said(rds, "pi")),
                          line(Text::rds_pty, said(rds, "pty")), flag(Text::rds_tp, rds, "tp"),
                          flag(Text::rds_ta, rds, "ta"), flag(Text::rds_ms, rds, "ms"),
                          line(Text::w_clock, said(rds, "ct")),
                          line(Text::w_alternatives, alternatives.empty() ? std::string("-") : alternatives + " MHz"),
                          line(Text::w_groups, said(rds, "groups_per_second", 1)),
                          line(Text::w_block_errors, said(rds, "block_error_rate", 3))}});
        const json::Value* spectrum = at(mpx, "spectrum");
        const json::Value* levels = at(spectrum, "level_db");
        const json::Value* start = at(spectrum, "start_hz");
        const json::Value* step = at(spectrum, "step_hz");
        if (levels != nullptr && levels->kind == Kind::Array && start != nullptr && start->kind == Kind::Number &&
            step != nullptr && step->kind == Kind::Number) {
            for (const json::Value& level : levels->items) {
                if (level.kind == Kind::Number && c.spectrum.size() < kMaxPoints) {
                    c.spectrum.push_back(static_cast<float>(std::clamp(level.number, -200.0, 40.0)));
                }
            }
            c.start_hz = start->number;
            c.step_hz = step->number;
        }
        out.push_back(std::move(c));
    }
    return out;
}

inline std::vector<DabChannel> parse_dab(std::string_view body) {
    using namespace wave;
    std::vector<DabChannel> out;
    const auto doc = json::parse(body);
    const auto* list = channel_list(doc);
    if (list == nullptr) {
        return out;
    }
    for (const json::Value& item : *list) {
        DabChannel c;
        c.number = channel_number(item);
        if (c.number == 0 || out.size() >= kMaxChannels) {
            continue;
        }
        c.hardware = item.string_at("origin") == "HARDWARE";
        c.quality = clean(item.string_at("quality"), 24);
        const json::Value* ensemble = at(&item, "ensemble");
        const json::Value* capacity = at(&item, "capacity");
        const json::Value* fic = at(&item, "fic");
        const json::Value* msc = at(&item, "msc");
        const json::Value* failed = at(&item, "errors");
        c.multiplex.push_back(
            {Text::ensemble, {},
             {line(Text::w_block, said(&item, "block")), line(Text::w_frequency, mhz(&item, "frequency_hz")),
              flag(Text::w_on_air, &item, "on_air"), line(Text::w_label, said(ensemble, "label")),
              line(Text::w_short_label, said(ensemble, "short_label")),
              line(Text::w_identifier, said(ensemble, "eid") + "  ECC " + said(ensemble, "ecc")),
              line(Text::w_mode, said(ensemble, "mode")),
              line(Text::w_capacity, said(capacity, "used_cu") + " / " + said(capacity, "total_cu") + " CU")}});
        c.multiplex.push_back(
            {Text::w_errors, {},
             {line(Text::w_fibs, said(fic, "fibs")), errors(Text::w_fic_errors, fic, "crc_errors"),
              line(Text::w_frames, said(msc, "frames")), line(Text::w_corrected, said(msc, "rs_corrected")),
              errors(Text::w_uncorrected, msc, "rs_uncorrected"), errors(Text::w_au_errors, msc, "au_crc_errors"),
              errors(Text::w_underruns, failed, "input_underruns"), errors(Text::w_input_losses, failed, "input_losses"),
              errors(Text::w_late, failed, "late_frames")}});

        const json::Value* subchannels = at(&item, "subchannels");
        const json::Value* services = at(&item, "services");
        if (services != nullptr && services->kind == Kind::Array) {
            for (const json::Value& service : services->items) {
                if (c.services.size() >= kMaxListed || service.kind != Kind::Object) {
                    continue;
                }
                std::string carried;
                const json::Value* ids = at(&service, "subchannel_ids");
                if (ids != nullptr && ids->kind == Kind::Array && subchannels != nullptr && subchannels->kind == Kind::Array) {
                    for (const json::Value& id : ids->items) {
                        for (const json::Value& sub : subchannels->items) {
                            const json::Value* own = at(&sub, "id");
                            if (own != nullptr && own->kind == Kind::Number && id.kind == Kind::Number &&
                                own->number == id.number && carried.size() < 120) {
                                const json::Value* protection = at(&sub, "protection");
                                carried += (carried.empty() ? "" : "  +  ") + wave::number(id.number, 0) + ": " +
                                           said(&sub, "bitrate_kbps", 0, "kbit/s") + ", " + said(&sub, "size_cu", 0, "CU") +
                                           ", " + said(protection, "profile") + " " + said(protection, "level");
                                if (at(&sub, "start_cu") != nullptr) {
                                    carried += ", @ " + said(&sub, "start_cu", 0, "CU");
                                }
                            }
                        }
                    }
                }
                const json::Value* audio = at(&service, "audio");
                c.services.push_back(
                    {Text::w_service, said(&service, "label"),
                     {line(Text::w_identifier, said(&service, "sid")),
                      line(Text::w_short_label, said(&service, "short_label")),
                      line(Text::rds_pty, said(&service, "programme_type")),
                      line(Text::language, said(&service, "language")),
                      line(Text::format, said(&service, "kind") + "  " + said(&service, "codec")),
                      line(Text::subchannels, carried.empty() ? std::string("-") : carried),
                      line(Text::w_levels, both(audio, "level_left_dbfs", "level_right_dbfs", "dBFS")),
                      flag(Text::w_silence, audio, "silence", true), line(Text::w_dls, said(&service, "dls")),
                      flag(Text::w_slideshow, &service, "slideshow")}});
                meters(c.services.back(), audio);
                if (ids != nullptr && ids->kind == Kind::Array && !ids->items.empty() && ids->items[0].kind == Kind::Number) {
                    c.services.back().live_id = "chain:" + std::to_string(c.number) + ":" + wave::number(ids->items[0].number, 0);
                }
            }
        }

        const json::Value* eti = at(&item, "eti");
        const json::Value* edi = at(&item, "edi");
        const json::Value* tist = at(&item, "tist");
        c.outputs.push_back({Text::w_output, "ETI",
                             {flag(Text::al_active, eti, "active"), line(Text::w_frames, said(eti, "frames")),
                              line(Text::w_frame_bytes, said(eti, "frame_bytes")),
                              line(Text::w_counters, said(eti, "fct") + " / " + said(eti, "fp")),
                              errors(Text::w_crc_errors, eti, "crc_errors"), errors(Text::w_lost, eti, "lost_frames")}});
        c.outputs.push_back({Text::w_output, "EDI",
                             {flag(Text::al_active, edi, "active"), line(Text::w_transport, said(edi, "transport")),
                              line(Text::w_destination, said(edi, "destination")), flag(Text::w_pft, edi, "pft"),
                              line(Text::w_fec, said(edi, "fec")), line(Text::w_packets, said(edi, "packets")),
                              errors(Text::w_lost, edi, "lost_packets"),
                              line(Text::w_bit_rate, said(edi, "bits_per_second", 0, "bit/s"))}});
        c.outputs.push_back({Text::w_output, "TIST",
                             {flag(Text::al_active, tist, "present"), line(Text::w_ticks, said(tist, "ticks")),
                              line(Text::w_offset, said(tist, "offset_ms", 0, "ms"))}});
        out.push_back(std::move(c));
    }
    return out;
}

}  // namespace synwave::hmi
