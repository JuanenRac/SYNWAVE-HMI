// =============================================================================
// SYNWAVE - main/ui_processor.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The audio processor on the screen, FM and DAB apart, one unit for each channel: which processor is being changed,
// switch and bypass, presets, level, loudness, gain reduction, spectrum and MPX meters, and the settings of each stage.
// Every change is confirmed, needs a person signed in or the technician code, and the server decides. A stage is marked
// as working only while the server says it changes the sound.
#include <algorithm>
#include <array>
#include <optional>
#include <string>

#include "meter_widget.hpp"
#include "themes.hpp"
#include "ui.hpp"
#include "wave.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

// Figures and names of the server are Latin text in every language of the screen.
void as_data(lv_obj_t* object) { lv_obj_set_style_text_font(object, &synwave_font_latin_s, 0); }

struct Named {
    const char* id;
    Text words;
};
constexpr Named kStageNames[] = {
    {"low_cut", Text::proc_s_low_cut},   {"agc", Text::proc_s_agc},
    {"multiband", Text::proc_s_multiband}, {"drive", Text::proc_s_drive},
    {"preemphasis", Text::proc_s_preemphasis}, {"limiter", Text::proc_s_limiter},
    {"loudness", Text::proc_s_loudness}, {"slow_gain", Text::proc_s_slow_gain},
    {"silence_duck", Text::proc_s_silence_duck}, {"true_peak", Text::proc_s_true_peak},
};
constexpr Named kParamNames[] = {
    {"low_cut_hz", Text::proc_p_low_cut_hz},
    {"agc_target_db", Text::proc_p_agc_target_db},
    {"agc_range_db", Text::proc_p_agc_range_db},
    {"agc_up_db_s", Text::proc_p_agc_up_db_s},
    {"agc_down_db_s", Text::proc_p_agc_down_db_s},
    {"agc_gate_db", Text::proc_p_agc_gate_db},
    {"multiband_crossovers_hz", Text::proc_p_multiband_crossovers_hz},
    {"multiband_threshold_db", Text::proc_p_multiband_threshold_db},
    {"multiband_ratio", Text::proc_p_multiband_ratio},
    {"multiband_attack_ms", Text::proc_p_multiband_attack_ms},
    {"multiband_release_ms", Text::proc_p_multiband_release_ms},
    {"multiband_gain_db", Text::proc_p_multiband_gain_db},
    {"drive_db", Text::proc_p_drive_db},
    {"preemphasis_us", Text::proc_p_preemphasis_us},
    {"limiter_lookahead_ms", Text::proc_p_limiter_lookahead_ms},
    {"limiter_release_ms", Text::proc_p_limiter_release_ms},
};
constexpr Named kPresetNames[] = {
    {"factory:fm:neutral", Text::proc_pr_neutral},
    {"factory:fm:music", Text::proc_pr_music},
    {"factory:fm:speech", Text::proc_pr_speech},
};

template <std::size_t N>
Text named(const Named (&table)[N], const std::string& id) {
    for (const Named& one : table) {
        if (id == one.id) {
            return one.words;
        }
    }
    return Text::count;
}

constexpr int kSpectrumHeight = 110;
constexpr float kFloorDb = -60.0F;

lv_obj_t* block_of(lv_obj_t* parent, int x, int y, int width, int height, std::uint32_t fill) {
    lv_obj_t* object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(fill), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
    return object;
}

std::string decibels(const std::optional<float>& value) { return value ? wave::number(*value, 1) : std::string("-"); }

}  // namespace

// An order waits here while the technician code and the confirmation are asked.
void Ui::processor_order(const std::string& path, const std::string& body) {
    pending_key_ = path;
    pending_literal_ = body;
    close_dialog();
    protect(Question::Processor);
}

void Ui::moving(std::function<void()> draw) {
    draw();
    live_.push_back(std::move(draw));
}

void Ui::processor_choose(bool fm, int channel) {
    processor_fm_ = fm;
    processor_channel_ = channel;
    if (actions_.processor_unit) {
        actions_.processor_unit(processor_unit_id(fm, channel));
    }
    build_page();
}

std::string Ui::processor_key() const {
    const ProcessorView& p = model_.processor;
    std::string key = std::to_string(p.loaded) + std::to_string(processor_fm_) + std::to_string(processor_channel_) +
                      std::to_string(static_cast<int>(model_.processor_write)) + model_.processor_code + model_.user +
                      std::to_string(model_.may_programme) + std::to_string(model_.pin_mode) + std::to_string(model_.code_set) +
                      std::to_string(meters_view_);
    if (const ProcessorUnit* unit = p.unit(processor_fm_, processor_channel_)) {
        key += std::to_string(unit->on) + std::to_string(unit->bypass);
        for (const ProcessorValue& value : unit->values) {
            key += processor_literal(value) + ';';
        }
    }
    for (const ProcessorPreset& preset : p.presets) {
        key += preset.id + preset.name;
    }
    return key + std::to_string(p.units.size());
}

void Ui::build_processor() {
    const Palette& colors = theme(model_.settings.theme);
    if (!server_page()) {
        return;
    }
    const ProcessorView& p = model_.processor;
    if (!p.loaded || p.units.empty()) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    // FM and DAB are two processors: the one shown is named
    if (!p.has(processor_fm_)) {
        processor_fm_ = !processor_fm_;
    }
    if (p.unit(processor_fm_, processor_channel_) == nullptr) {
        processor_channel_ = 1;
    }
    const ProcessorUnit* found = p.unit(processor_fm_, processor_channel_);
    if (found == nullptr) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    const ProcessorUnit unit = *found;
    if (actions_.processor_unit) {
        actions_.processor_unit(unit.id);  // the meters are those of the unit shown
    }
    const bool may = model_.may_programme && (!model_.user.empty() || (!model_.pin_mode && model_.code_set)) &&
                     model_.processor_write != WritePhase::Sending;

    lv_obj_t* tabs = row(content_);
    for (const bool fm : {true, false}) {
        if (p.has(fm)) {
            edit_button(tabs, fm ? "FM" : "DAB+", true, [this, fm] { processor_choose(fm, processor_channel_); }, processor_fm_ == fm);
        }
    }
    for (const ProcessorUnit& other : p.units) {
        if (other.fm == processor_fm_) {
            const int channel = other.channel;
            edit_button(tabs, std::to_string(channel), true, [this, channel] { processor_choose(processor_fm_, channel); },
                        processor_channel_ == channel);
        }
    }

    lv_obj_t* head = card(tr(as_int(processor_fm_ ? Text::proc_engine_fm : Text::proc_engine_dab)),
                          unit.on && !unit.bypass ? colors.ok : colors.border);
    wrapped(head, tr(as_int(Text::proc_not_sent)), colors.muted);
    const std::string path = processor_unit_path(unit.id);
    switch_row(head, tr(as_int(Text::proc_on)), unit.on, may,
               [this, path](bool on) { processor_order(path, processor_on_body(on)); });
    switch_row(head, tr(as_int(Text::proc_bypass)), unit.bypass, may,
               [this, path](bool on) { processor_order(path, processor_bypass_body(on)); });
    if (!unit.on || unit.bypass) {
        label(head, tr(as_int(Text::proc_untouched)), 0, colors.muted);
    }
    if (model_.processor_write == WritePhase::Refused) {
        const std::string said = tr(as_int(Text::proc_refused));
        wrapped(head, model_.processor_code.empty() ? said : said + " (" + model_.processor_code + ")", colors.danger);
    }
    if (!may && model_.processor_write != WritePhase::Sending) {
        wrapped(head,
                tr(as_int(!model_.may_programme ? (model_.pin_mode && model_.user.empty() ? Text::sign_to_change : Text::cfg_no_permission)
                                                : Text::sign_to_change)),
                colors.warning);
    }

    processor_meters(unit);

    if (processor_fm_) {
        lv_obj_t* presets = card(tr(as_int(Text::proc_preset)), colors.border);
        lv_obj_t* buttons = row(presets);
        for (const ProcessorPreset& preset : p.presets) {
            if (preset.fm != processor_fm_) {
                continue;
            }
            const Text own = named(kPresetNames, preset.id);
            const std::string id = preset.id;
            lv_obj_t* one = edit_button(buttons, own == Text::count ? preset.name : std::string(tr(as_int(own))), may,
                                        [this, path, id] { processor_order(path, processor_preset_body(id)); });
            if (own == Text::count) {
                as_data(lv_obj_get_child(one, 0));
            }
        }
        symbol_button(buttons, LV_SYMBOL_SAVE, may, [this, unit] {
            value_window(tr(as_int(Text::proc_name)), "", 32, false, [this, unit](const std::string& typed) {
                if (!typed.empty()) {
                    processor_order(kProcessorPresetsPath, processor_save_body(unit, typed));
                }
            });
        });
    }

    for (const ProcessorStage& stage : processor_fm_ ? p.fm_stages : p.dab_stages) {
        processor_stage(unit, stage, may);
    }
}

void Ui::processor_meters(const ProcessorUnit& unit) {
    const Palette& colors = theme(model_.settings.theme);
    const std::string id = unit.id;
    // nothing is drawn from the meters of another unit
    const auto frame = [this, id]() -> const ProcessorFrame& {
        static const ProcessorFrame none;
        return model_.processor.frame.loaded && model_.processor.frame.unit == id ? model_.processor.frame : none;
    };

    lv_obj_t* levels = card("", colors.border);
    view_selector(levels);
    for (const bool output : {false, true}) {
        if (meters_view_ == (output ? 1 : 2)) {
            continue;
        }
        label(levels, tr(as_int(output ? Text::proc_out : Text::proc_in)), 0, colors.muted);
        for (std::size_t side = 0; side < 2; ++side) {
            lv_obj_t* holder = lv_obj_create(levels);
            lv_obj_remove_style_all(holder);
            lv_obj_set_size(holder, LV_PCT(100), 24);
            lv_obj_remove_flag(holder, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t* name = label(holder, side == 0 ? "L" : "R", 0, colors.muted);
            as_data(name);
            lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
            lv_obj_t* bar = meter_bar_create(holder, 540, 20);
            lv_obj_align(bar, LV_ALIGN_LEFT_MID, 28, 0);
            lv_obj_t* said = label(holder, "-", 0, colors.text);
            as_data(said);
            lv_obj_align(said, LV_ALIGN_RIGHT_MID, 0, 0);
            moving([bar, said, frame, output, side] {
                const ProcessorFrame& f = frame();
                const std::optional<float>& peak = output ? f.output_peak[side] : f.input_peak[side];
                const std::optional<float>& rms = output ? f.output_rms[side] : f.input_rms[side];
                meter_bar_set(bar, peak, rms);
                const std::string words = decibels(peak) + " / " + decibels(rms) + " dBFS";
                if (words != lv_label_get_text(said)) {
                    lv_label_set_text(said, words.c_str());
                }
            });
        }
    }
    const auto figure = [this, &colors](lv_obj_t* parent, Text name, std::function<std::string()> read) {
        lv_obj_t* holder = edit_row(parent, tr(as_int(name)), "-", true);
        live(lv_obj_get_child(holder, 1), [read = std::move(read), &colors] { return std::make_pair(read(), colors.text); });
    };
    figure(levels, Text::proc_loudness, [frame] {
        const ProcessorFrame& f = frame();
        return decibels(f.momentary) + " / " + decibels(f.short_term) + " / " + decibels(f.integrated) + " LUFS";
    });
    figure(levels, Text::proc_reduction, [this, frame] {
        const ProcessorFrame& f = frame();
        std::string out;
        const auto add = [this, &out](Text name, const std::optional<float>& value) {
            if (value) {
                out += (out.empty() ? "" : "\n") + std::string(tr(as_int(name))) + " " + decibels(value) + " dB";
            }
        };
        add(Text::proc_s_agc, f.agc_gain);
        add(Text::proc_s_slow_gain, f.leveller_gain);
        if (!f.band_reduction.empty()) {
            out += (out.empty() ? "" : "\n") + std::string(tr(as_int(Text::proc_s_multiband))) + "\n";
            for (const float band : f.band_reduction) {
                out += "  " + wave::number(band, 1);
            }
        }
        add(Text::proc_s_limiter, f.limiter_reduction);
        return out.empty() ? std::string("-") : out;
    });
    if (unit.fm) {
        figure(levels, Text::proc_mpx, [frame] {
            const ProcessorFrame& f = frame();
            if (!f.mpx || !f.deviation || !f.deviation_limit || !f.pilot) {
                return std::string("-");
            }
            return wave::number(*f.deviation / 1000.0, 1) + " / " + wave::number(*f.deviation_limit / 1000.0, 0) + " kHz  -  " +
                   wave::number(*f.pilot / 1000.0, 1) + " kHz  -  " + decibels(f.mpx_power) + " dBr";
        });
    }

    lv_obj_t* spectrum = card(tr(as_int(Text::proc_spectrum)), colors.border);
    lv_obj_t* drawing = lv_obj_create(spectrum);
    lv_obj_remove_style_all(drawing);
    lv_obj_set_size(drawing, 760, kSpectrumHeight + 24);
    lv_obj_remove_flag(drawing, LV_OBJ_FLAG_SCROLLABLE);
    static constexpr const char* kHz[kProcessorBands] = {"31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"};
    for (std::size_t band = 0; band < kProcessorBands; ++band) {
        const int x = static_cast<int>(band) * 76;
        std::array<lv_obj_t*, 2> bars = {block_of(drawing, x + 6, kSpectrumHeight - 2, 28, 2, colors.muted),
                                         block_of(drawing, x + 38, kSpectrumHeight - 2, 28, 2, colors.accent)};
        lv_obj_t* name = label(drawing, kHz[band], 0, colors.muted);
        as_data(name);
        lv_obj_set_pos(name, x + 20, kSpectrumHeight + 2);
        moving([bars, frame, band] {
            const ProcessorFrame& f = frame();
            for (std::size_t side = 0; side < 2; ++side) {
                const std::vector<float>& values = side == 0 ? f.input_spectrum : f.output_spectrum;
                const float db = band < values.size() ? std::max(kFloorDb, std::min(0.0F, values[band])) : kFloorDb;
                const int height = std::max(2, static_cast<int>((db - kFloorDb) / -kFloorDb * kSpectrumHeight));
                lv_obj_set_height(bars[side], height);
                lv_obj_set_y(bars[side], kSpectrumHeight - height);
            }
        });
    }
}

// One stage of the chain: whether it works now, its switch and its settings.
void Ui::processor_stage(const ProcessorUnit& unit, const ProcessorStage& stage, bool may) {
    const Palette& colors = theme(model_.settings.theme);
    const Text title = named(kStageNames, stage.id);
    lv_obj_t* box = card(title == Text::count ? stage.id : std::string(tr(as_int(title))), colors.border);
    const std::string id = unit.id;
    const std::string stage_id = stage.id;
    moving([this, box, id, stage_id, &colors] {
        const ProcessorFrame& f = model_.processor.frame;
        const bool works = f.loaded && f.unit == id && f.runs(stage_id);
        lv_obj_set_style_border_color(box, lv_color_hex(works ? colors.ok : colors.border), 0);
    });
    const std::string path = processor_unit_path(unit.id);
    // a stage with nothing to set says whether it is working
    if (stage.switch_key.empty() && stage.params.empty()) {
        lv_obj_t* said = label(box, "", 0, colors.muted);
        live(said, [this, id, stage_id, &colors] {
            const ProcessorFrame& f = model_.processor.frame;
            const bool works = f.loaded && f.unit == id && f.runs(stage_id);
            return std::make_pair(std::string(tr(as_int(works ? Text::ed_on : Text::ed_off))), works ? colors.ok : colors.muted);
        });
    }
    if (const ProcessorValue* value = stage.switch_key.empty() ? nullptr : unit.value(stage.switch_key)) {
        const std::string key = value->key;
        switch_row(box, title == Text::count ? stage.id : std::string(tr(as_int(title))), value->on, may,
                   [this, path, key](bool on) { processor_order(path, processor_value_body(key, on ? "true" : "false")); });
    }
    for (const ProcessorParam& param : stage.params) {
        const ProcessorValue* value = unit.value(param.key);
        if (value == nullptr) {
            continue;
        }
        const Text words = named(kParamNames, param.key);
        const std::string name = words == Text::count ? param.key : std::string(tr(as_int(words)));
        if (param.choice) {
            lv_obj_t* holder = edit_row(box, name, "", false);
            lv_label_set_text(lv_obj_get_child(holder, 1), "");
            for (const std::string& choice : param.choices) {
                const std::string key = param.key;
                lv_obj_t* one = edit_button(holder, choice == "off" ? std::string(tr(as_int(Text::ed_off))) : choice + " " + param.unit, may,
                                            [this, path, key, choice] { processor_order(path, processor_value_body(key, json::quote(choice))); },
                                            value->word == choice);
                if (choice != "off") {
                    as_data(lv_obj_get_child(one, 0));
                }
            }
            continue;
        }
        lv_obj_t* holder = edit_row(box, name + (param.unit.empty() ? "" : " (" + param.unit + ")"), "", false);
        lv_label_set_text(lv_obj_get_child(holder, 1), "");
        // one button for each value (for each band where there are several): a tap changes it
        for (std::size_t at = 0; at < value->numbers.size(); ++at) {
            const ProcessorValue kept = *value;
            const std::string shown = processor_number(value->numbers[at]);
            lv_obj_t* one = edit_button(holder, shown, may, [this, path, kept, param, at, name, shown] {
                value_window(name, shown, 10, true, [this, path, kept, param, at](const std::string& typed) {
                    const std::optional<double> number = processor_typed(param, typed);
                    if (!number) {
                        return;
                    }
                    ProcessorValue changed = kept;
                    changed.numbers[at] = *number;
                    processor_order(path, processor_value_body(changed.key, processor_literal(changed)));
                });
            });
            as_data(lv_obj_get_child(one, 0));
        }
    }
}

}  // namespace synwave::hmi
