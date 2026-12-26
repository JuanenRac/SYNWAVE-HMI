// =============================================================================
// SYNWAVE - main/ui_audio.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The points of the audio path on the screen: the levels at the input and the output, together or apart, and listening
// to one point at a time on the loudspeaker. A point that is not measured from real sound carries a warning mark.
// Listening needs the computer on the USB cable and has to be switched on in the server.
#include <algorithm>
#include <array>
#include <optional>
#include <string>

#include "meter_widget.hpp"
#include "themes.hpp"
#include "ui.hpp"
#include "wave.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(lv_font_montserrat_24);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

Text point_words(const std::string& point) {
    if (point == "stream") {
        return Text::au_stream;
    }
    if (point == "encoder_in") {
        return Text::au_encoder_in;
    }
    if (point == "encoder_out") {
        return Text::au_encoder_out;
    }
    return point == "processor_in" ? Text::au_processor_in : Text::au_processor_out;
}

constexpr int kVolumeStep = 10;

}  // namespace

// A button that shows only a symbol.
lv_obj_t* Ui::symbol_button(lv_obj_t* parent, const char* symbol, bool on, std::function<void()> run, bool chosen) {
    lv_obj_t* object = edit_button(parent, symbol, on, std::move(run), chosen);
    lv_obj_set_style_text_font(lv_obj_get_child(object, 0), &lv_font_montserrat_24, 0);
    lv_obj_set_style_min_width(object, 72, 0);
    return object;
}

// Input, output or both, chosen with icons; the words say which is which.
void Ui::view_selector(lv_obj_t* parent) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* holder = row(parent);
    const auto one = [this, holder](const char* symbol, int view) {
        symbol_button(holder, symbol, true, [this, view] {
            meters_view_ = view;
            build_page();
        }, meters_view_ == view);
    };
    one(LV_SYMBOL_DOWNLOAD, 1);
    one(LV_SYMBOL_UPLOAD, 2);
    one(LV_SYMBOL_LIST, 0);
    label(holder, tr(as_int(meters_view_ == 1 ? Text::proc_in : meters_view_ == 2 ? Text::proc_out : Text::au_both)), 0, colors.muted);
}

void Ui::audio_choose(const std::string& source) {
    audio_source_ = source;
    if (actions_.audio_source) {
        actions_.audio_source(source);
    }
    build_page();
}

std::string Ui::audio_key() const {
    const AudioView& a = model_.audio;
    std::string key = std::to_string(a.loaded) + std::to_string(a.listen) + std::to_string(model_.audio_offered) + audio_source_ +
                      std::to_string(meters_view_) + std::to_string(volume_) + model_.listen.source + model_.listen.point +
                      std::to_string(model_.listen.sounding) + model_.listen.reason;
    for (const AudioSource& source : a.sources) {
        key += source.id + source.name;
        for (const AudioPoint& point : source.points) {
            key += point.point + std::to_string(point.simulated);
        }
    }
    return key;
}

void Ui::build_audio() {
    const Palette& colors = theme(model_.settings.theme);
    if (!server_page()) {
        return;
    }
    const AudioView& a = model_.audio;
    if (!a.loaded || a.sources.empty()) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    if (a.source(audio_source_) == nullptr) {
        audio_source_ = a.sources.front().id;
    }
    if (actions_.audio_source) {
        actions_.audio_source(audio_source_);
    }
    const AudioSource source = *a.source(audio_source_);

    lv_obj_t* sources = row(content_);
    for (const AudioSource& other : a.sources) {
        const std::string id = other.id;
        lv_obj_t* one = edit_button(sources, other.name, true, [this, id] { audio_choose(id); }, id == source.id);
        lv_obj_set_style_text_font(lv_obj_get_child(one, 0), &synwave_font_latin_s, 0);
    }

    const bool can_listen = model_.audio_offered && a.listen;
    lv_obj_t* head = card("", colors.border);
    view_selector(head);
    lv_obj_t* loud = row(head);
    lv_obj_set_style_text_font(label(loud, LV_SYMBOL_VOLUME_MID, 1, colors.muted), &lv_font_montserrat_24, 0);
    const auto volume = [this](int by) {
        volume_ = std::max(0, std::min(100, volume_ + by));
        if (actions_.volume) {
            actions_.volume(volume_);
        }
        build_page();
    };
    symbol_button(loud, LV_SYMBOL_MINUS, volume_ > 0, [volume] { volume(-kVolumeStep); });
    label(loud, std::to_string(volume_), 1, colors.text);
    symbol_button(loud, LV_SYMBOL_PLUS, volume_ < 100, [volume] { volume(kVolumeStep); });
    if (!model_.audio_offered) {
        wrapped(head, tr(as_int(Text::au_cable)), colors.muted);
    } else if (!a.listen) {
        wrapped(head, tr(as_int(Text::au_off)), colors.muted);
    }
    if (!model_.listen.reason.empty()) {
        wrapped(head, std::string(tr(as_int(Text::au_ended))) + " (" + model_.listen.reason + ")", colors.warning);
    }

    for (const AudioPoint& point : source.points) {
        const bool output = audio_point_out(point.point);
        if ((meters_view_ == 1 && output) || (meters_view_ == 2 && !output)) {
            continue;
        }
        const bool sounding = model_.listen.source == source.id && model_.listen.point == point.point;
        lv_obj_t* box = card("", sounding ? colors.ok : colors.border);
        lv_obj_t* line = row(box);
        const std::string id = source.id;
        const std::string name = point.point;
        symbol_button(line, sounding ? LV_SYMBOL_STOP : LV_SYMBOL_VOLUME_MAX, can_listen || sounding, [this, id, name, sounding] {
            if (actions_.listen) {
                actions_.listen(sounding ? std::string() : id, sounding ? std::string() : name);
            }
        }, sounding);
        label(line, tr(as_int(point_words(point.point))), 1, colors.text);
        if (point.simulated) {
            lv_obj_set_style_text_font(label(line, LV_SYMBOL_WARNING, 1, colors.warning), &lv_font_montserrat_24, 0);
        }
        for (std::size_t side = 0; side < 2; ++side) {
            lv_obj_t* holder = lv_obj_create(box);
            lv_obj_remove_style_all(holder);
            lv_obj_set_size(holder, LV_PCT(100), 24);
            lv_obj_remove_flag(holder, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t* channel = label(holder, side == 0 ? "L" : "R", 0, colors.muted);
            lv_obj_set_style_text_font(channel, &synwave_font_latin_s, 0);
            lv_obj_align(channel, LV_ALIGN_LEFT_MID, 0, 0);
            lv_obj_t* bar = meter_bar_create(holder, 540, 20);
            lv_obj_align(bar, LV_ALIGN_LEFT_MID, 28, 0);
            lv_obj_t* said = label(holder, "-", 0, colors.text);
            lv_obj_set_style_text_font(said, &synwave_font_latin_s, 0);
            lv_obj_align(said, LV_ALIGN_RIGHT_MID, 0, 0);
            moving([this, bar, said, id, name, side] {
                const AudioPoint* level = model_.audio.metered == id ? model_.audio.level(name) : nullptr;
                const std::optional<float> peak = level != nullptr ? level->peak[side] : std::nullopt;
                const std::optional<float> rms = level != nullptr ? level->rms[side] : std::nullopt;
                meter_bar_set(bar, peak, rms);
                const std::string words = (peak ? wave::number(*peak, 1) : std::string("-")) + " / " +
                                          (rms ? wave::number(*rms, 1) : std::string("-")) + " dBFS";
                if (words != lv_label_get_text(said)) {
                    lv_label_set_text(said, words.c_str());
                }
            });
        }
    }
}

}  // namespace synwave::hmi
