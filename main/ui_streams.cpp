// =============================================================================
// SYNWAVE - main/ui_streams.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The DAB/DAB+ multiplex of streaming stations on the screen: its name and capacity, the stations with broadcast level
// meters, and the windows that add, change, reorder and remove them, rename the multiplex, keep and load whole
// multiplexes and stop or start the output. Every order is confirmed, needs a person signed in or the technician code,
// and the server decides. Software only: no radio output.
#include <algorithm>
#include <cstdio>
#include <string>

#include "meter_widget.hpp"
#include "json.hpp"
#include "themes.hpp"
#include "ui.hpp"
#include "wave.hpp"
#include <cstdlib>

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

// Words of the server (names, states) are Latin text in every language of the screen.
void as_data(lv_obj_t* object) { lv_obj_set_style_text_font(object, &synwave_font_latin_s, 0); }

constexpr int kTop = 56;  // the bar with stop and mute stays uncovered
constexpr int BOARD_W = 1024, BOARD_H = 600;
constexpr std::uint32_t kMeterRed = 0xFF2A3C, kMeterOff = 0x20242C;
constexpr int kStationBitrates[] = {32, 40, 48, 56, 64, 72, 80, 88, 96, 104, 112, 120, 128, 136, 144, 152, 160, 168, 176, 184, 192};

lv_obj_t* box_of(lv_obj_t* parent, int width, int height, std::uint32_t fill) {
    lv_obj_t* object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(fill), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
    return object;
}

}  // namespace

// One channel of the level meter (core/meter.hpp): a segmented bar with its average, peak and held peak that moves by
// itself, a lamp for full scale and the figure. The scale is under the right channel.
void Ui::meter(lv_obj_t* parent, std::function<const StreamStation*()> of, bool right,
               std::vector<std::function<void()>>& into, int width, std::function<std::string()> live_id) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* holder = lv_obj_create(parent);
    lv_obj_remove_style_all(holder);
    lv_obj_set_size(holder, LV_PCT(100), 26);
    lv_obj_remove_flag(holder, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* side = label(holder, right ? "R" : "L", 0, colors.muted);
    as_data(side);
    lv_obj_align(side, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t* bar = meter_bar_create(holder, width, 22);
    lv_obj_align(bar, LV_ALIGN_LEFT_MID, 28, 0);
    if (!live_id) {
        live_id = [of]() {
            const StreamStation* station = of();
            return station != nullptr && station->id > 0 ? "station:" + std::to_string(station->id) : std::string();
        };
    }
    const auto newest = [this, live_id, right](std::optional<float>& peak, std::optional<float>& average) {
        if (!model_.settings.live_meters || !actions_.live_level) {
            return false;
        }
        const std::string id = live_id();
        const std::optional<live::Meter> meter = id.empty() ? std::nullopt : actions_.live_level(id);
        if (!meter) {
            return false;
        }
        peak = meter->peak[right ? 1 : 0];
        average = meter->rms[right ? 1 : 0];
        return true;
    };
    meter_bar_source(bar, newest);
    lv_obj_t* lamp = box_of(holder, 22, 18, kMeterOff);
    lv_obj_align(lamp, LV_ALIGN_LEFT_MID, width + 40, 0);
    lv_obj_set_style_radius(lamp, 9, 0);
    lv_obj_t* said = label(holder, "-", 0, colors.text);
    as_data(said);
    lv_obj_set_width(said, 130);
    lv_obj_set_style_text_align(said, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(said, LV_ALIGN_RIGHT_MID, 0, 0);
    if (right) {
        lv_obj_t* scale = meter_scale_create(parent, width, colors.muted, &synwave_font_latin_s);
        lv_obj_set_style_margin_left(scale, 8, 0);
    }
    into.push_back([this, bar, lamp, said, of = std::move(of), right, newest] {
        static const StreamStation nothing;
        const StreamStation* found = of();
        const StreamStation& station = found != nullptr ? *found : nothing;
        const std::optional<float>& peak = right ? station.peak_right : station.peak_left;
        const std::optional<float>& mean = right ? station.rms_right : station.rms_left;
        meter_bar_set(bar, peak, mean);
        std::optional<float> read = peak;
        std::optional<float> read_mean = mean;
        newest(read, read_mean);  // the figure is that of the bar
        lv_obj_set_style_bg_color(lamp, lv_color_hex((right ? station.clip_right : station.clip_left) ? kMeterRed : kMeterOff), 0);
        const std::string words = read ? wave::number(*read, 1) + " dBFS" : std::string(tr(as_int(Text::stream_no_level)));
        if (words != lv_label_get_text(said)) {
            lv_obj_set_style_text_font(said, read ? &synwave_font_latin_s : lv_obj_get_style_text_font(state_label_, LV_PART_MAIN), 0);
            lv_label_set_text(said, words.c_str());
        }
    });
    into.back()();
}

bool Ui::streams_writable() const {
    return model_.may_change && editing(model_.settings, Editing::Multiplex) && (!model_.user.empty() || !model_.pin_mode);
}

// An order waits here while the technician code and the confirmation are asked.
void Ui::stations_order(const std::string& path, const std::string& body, Text question) {
    pending_key_ = path;
    pending_literal_ = body;
    pending_question_ = question;
    close_dialog();
    protect(Question::Streams);
}

void Ui::build_streams() {
    const Palette& colors = theme(model_.settings.theme);
    if (!server_page()) {
        return;
    }
    const StreamsView& s = model_.streams;
    if (!s.loaded) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    if (!s.enabled) {
        note(tr(as_int(Text::stream_not_set)), colors.muted);
        return;
    }
    const bool write = s.editable && streams_writable();
    const auto action = [this, &colors](lv_obj_t* parent, const std::string& words, std::function<void()> run, bool primary) {
        lv_obj_t* object = button(parent, words, std::move(run), primary ? colors.accent : colors.surface, primary ? colors.on_accent : colors.text);
        lv_obj_set_style_min_height(object, 52, 0);
        return object;
    };
    if (model_.streams_write == WritePhase::Refused) {
        const std::string& code = model_.streams_code;
        const Text why = code == "feature_off" ? Text::mx_e_off
                         : code == "capacity" ? Text::mx_e_capacity
                         : (code == "duplicate_sid" || code == "setup_exists") ? Text::mx_e_taken : Text::mx_e_value;
        std::string said = std::string(tr(as_int(Text::mx_refused))) + ". " + tr(as_int(why));
        if (why == Text::mx_e_value && !model_.streams_field.empty()) {
            said += " (" + model_.streams_field + ")";
        }
        note(said, colors.danger);
    }

    lv_obj_t* head = card("", s.alarms.empty() ? colors.accent : colors.danger);
    lv_obj_t* title = row(head);
    lv_obj_set_style_text_font(label(title, s.ensemble, 1, colors.text), &synwave_font_latin_m, 0);
    if (!s.eid.empty()) {
        as_data(label(title, "EId " + s.eid + "  ECC " + s.ecc + "  " + s.block, 0, colors.muted));
    }
    lv_obj_t* state = row(head);
    if (s.editable) {
        label(state, tr(as_int(s.output ? Text::mx_output_on : Text::mx_output_off)), 1, s.output ? colors.ok : colors.warning);
        if (!s.setup.empty()) {
            as_data(label(state, s.setup + ":", 0, colors.muted));
        }
        label(state, tr(as_int(s.setup.empty() || s.modified ? Text::mx_unsaved : Text::mx_is_saved)), 0,
              s.setup.empty() || s.modified ? colors.warning : colors.muted);
    }
    const Text chain = chain_text(s.chain);
    if (chain == Text::count) {
        as_data(label(state, s.chain, 0, colors.muted));
    } else {
        label(state, std::string(tr(as_int(Text::mux_name))) + ": " + tr(as_int(chain)), 0, s.chain == "running" ? colors.muted : colors.warning);
    }
    // the capacity of the multiplex, one piece for each station
    lv_obj_t* bar = box_of(head, 744, 16, colors.background);
    lv_obj_set_style_radius(bar, 6, 0);
    lv_obj_set_style_clip_corner(bar, true, 0);
    const int total = s.total_cu > 0 ? s.total_cu : 864;
    int from = 0;
    int piece = 0;
    for (const StreamStation& station : s.stations) {
        if (!station.enabled || station.capacity_units <= 0) {
            continue;
        }
        const int width = 744 * station.capacity_units / total;
        lv_obj_set_pos(box_of(bar, std::max(0, std::min(width - 2, 744 - from)), 16, piece % 2 == 0 ? colors.accent : colors.muted), from, 0);
        from += width;
        ++piece;
    }
    if (s.used_cu >= 0 && s.total_cu >= 0) {
        as_data(label(head, std::to_string(s.used_cu) + " / " + std::to_string(s.total_cu) + " CU", 0, colors.text));
    }
    for (const StationAlarm& alarm : s.alarms) {
        label(head, station_alarm_words(alarm), 0, alarm.critical ? colors.danger : colors.warning);
    }
    for (const std::string& where : s.outputs) {
        lv_obj_t* said = label(head, where, 0, colors.muted);
        as_data(said);
        lv_label_set_long_mode(said, LV_LABEL_LONG_DOT);
        lv_obj_set_width(said, LV_PCT(100));
    }
    if (s.network) {
        network_summary(head, *s.network);
    }
    if (s.leveller) {
        const std::string general = s.leveller->empty() ? std::string(tr(as_int(Text::enc_general)))
                                                        : leveller_name(*s.leveller, model_.settings.language);
        label(head, std::string(tr(as_int(Text::lv_title))) + ": " + general, 0, colors.muted);
    }
    label(head, tr(as_int(Text::stream_software)), 0, colors.muted);
    if (write) {
        // what the server has turned off is not offered; stopping is never refused
        const StationSwitches& on = s.switches;
        if (!(on.edit && on.ensemble && on.order && on.setups && on.output && on.preview && on.levels && on.network)) {
            label(head, tr(as_int(Text::mx_some_off)), 0, colors.warning);
        }
        lv_obj_t* orders = row(head);
        action(orders, tr(as_int(Text::mx_functions)), [this] { switches_window(); }, false);
        if (on.edit) {
            action(orders, tr(as_int(Text::mx_add)), [this] { station_window(-1); }, true);
        }
        if (on.edit && s.leveller) {
            action(orders, tr(as_int(Text::lv_title)), [this] { leveller_window(); }, false);
        }
        if (on.ensemble) {
            action(orders, tr(as_int(Text::mx_edit_name)), [this] { ensemble_window(); }, false);
        }
        if (on.setups) {
            action(orders, tr(as_int(Text::mx_saved_list)), [this] { saved_window(); }, false);
        }
        if (s.network) {
            action(orders, tr(as_int(Text::dn_title)), [this] { network_open(false); }, false);
        }
        const bool running = s.output;
        if (running || on.output) {
            action(orders, tr(as_int(running ? Text::mx_stop : Text::mx_start)), [this, running] {
                stations_order("/api/stations/output", running ? "{\"running\":false}" : "{\"running\":true}",
                               running ? Text::mx_q_stop : Text::mx_q_start);
            }, false);
        }
    } else if (s.editable) {
        lv_obj_t* why = label(head, tr(as_int(model_.pin_mode ? Text::dn_pin : Text::mx_no_right)), 0, colors.warning);
        lv_label_set_long_mode(why, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(why, LV_PCT(100));
    }
    if (s.stations.empty()) {
        note(tr(as_int(Text::stream_empty)), colors.muted);
    }
    for (std::size_t at = 0; at < s.stations.size(); ++at) {
        const StreamStation& station = s.stations[at];
        bool critical = false;
        for (const StationAlarm& alarm : station.alarms) {
            critical = critical || alarm.critical;
        }
        lv_obj_t* box = card("", critical ? colors.danger : (station.alarms.empty() ? colors.border : colors.warning));
        lv_obj_t* top = row(box);
        lv_obj_t* name = label(top, station.name, 1, colors.text);
        lv_obj_set_style_text_font(name, &synwave_font_latin_m, 0);
        const Text source = source_text(station.on_air);
        label(top, source == Text::count ? station.on_air : std::string(tr(as_int(source))), 0,
              station.on_air == "main" ? colors.ok : (station.on_air == "off" ? colors.muted : colors.warning));
        if (!station.enabled) {
            label(top, tr(as_int(Text::st_disabled)), 0, colors.muted);
        }
        if (station.bitrate > 0) {
            as_data(label(top, std::string(station.codec == "dab" ? "DAB" : "DAB+") + " " + std::to_string(station.bitrate) + " kbit/s", 0, colors.muted));
        }
        if (!station.mux_input.empty()) {
            const Text input = mux_input_text(station.mux_input);
            lv_obj_t* line = row(box);
            label(line, tr(as_int(Text::al_mux_input)), 0, colors.muted);
            lv_obj_t* said = label(line, input == Text::count ? station.mux_input : std::string(tr(as_int(input))), 0,
                                   station.mux_input == "ok" ? colors.ok : colors.warning);
            if (input == Text::count) {
                as_data(said);
            }
        }
        if (!station.title.empty()) {
            lv_obj_t* said = label(box, station.title, 0, colors.muted);
            as_data(said);
            lv_label_set_long_mode(said, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(said, LV_PCT(100));
        }
        const auto shown = [this, at]() -> const StreamStation* {
            return at < model_.streams.stations.size() ? &model_.streams.stations[at] : nullptr;
        };
        // an external encoder is neither heard nor metered here: where it is listened for, instead
        if (!station.encoder_in_use.empty() && station.external_encoder.empty() && station.encoder_in_use != "none") {
            label(box, std::string(tr(as_int(Text::enc_now))) + ": " + encoder_name(station.encoder_in_use), 0, colors.muted);
        }
        if (!station.leveller_in_use.empty()) {
            label(box, std::string(tr(as_int(Text::lv_now))) + ": " + leveller_name(station.leveller_in_use, model_.settings.language), 0, colors.muted);
        }
        const ExternalEncoder external = parse_external(station.external_encoder);
        if (external.kind.empty()) {
            meter(box, shown, false, live_, 540);
            meter(box, shown, true, live_, 540);
        } else {
            lv_obj_t* line = row(box);
            label(line, tr(as_int(Text::mx_f_external)), 0, colors.muted);
            as_data(label(line, std::string(external_name(external.kind)) + "  " + external.address + ":" + std::to_string(external.port), 0, colors.text));
        }
        if (station.tls == "off" || station.tls == "address_only") {
            lv_obj_t* said = label(box, tr(as_int(station.tls == "off" ? Text::mx_tls_off : Text::mx_tls_hls)), 0, colors.warning);
            lv_label_set_long_mode(said, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(said, LV_PCT(100));
        }
        if (!station.alarms.empty()) {
            lv_obj_t* alarms = row(box);
            for (const StationAlarm& alarm : station.alarms) {
                label(alarms, station_alarm_words(alarm), 0, alarm.critical ? colors.danger : colors.warning);
            }
        }
        if (write) {
            lv_obj_t* orders = row(box);
            const int id = station.id;
            if (s.switches.edit) {
                action(orders, tr(as_int(Text::mx_edit)), [this, id] { station_window(id); }, false);
            }
            for (const int step : {-1, 1}) {
                if (!s.switches.order) {
                    break;
                }
                lv_obj_t* move = action(orders, step < 0 ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, [this, at, step] { move_station(at, step); }, false);
                lv_obj_set_style_text_font(lv_obj_get_child(move, 0), &lv_font_montserrat_24, 0);
                lv_obj_set_width(move, 72);
                if ((step < 0 && at == 0) || (step > 0 && at + 1 >= s.stations.size())) {
                    lv_obj_add_state(move, LV_STATE_DISABLED);
                }
            }
            if (s.switches.edit) {
                action(orders, tr(as_int(Text::mx_remove)), [this, id] {
                    stations_order("/api/stations/" + std::to_string(id) + "/delete", "{}", Text::mx_q_remove);
                }, false);
            }
        }
    }
}

void Ui::move_station(std::size_t at, int step) {
    const auto& stations = model_.streams.stations;
    const std::size_t other = step < 0 ? at - 1 : at + 1;
    if (at >= stations.size() || other >= stations.size()) {
        return;
    }
    std::string ids;
    for (std::size_t i = 0; i < stations.size(); ++i) {
        const std::size_t from = i == at ? other : (i == other ? at : i);
        ids += (i == 0 ? "" : ",") + std::to_string(stations[from].id);
    }
    stations_order("/api/stations/order", "{\"ids\":[" + ids + "]}", Text::mx_q_apply);
}

// A window under the bar: a title with cancel and accept, a body that scrolls and the keyboard under it.
lv_obj_t* Ui::editor_window(const std::string& title, std::function<void()> accept) {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    dialog_ = lv_obj_create(lv_screen_active());
    lv_obj_set_size(dialog_, BOARD_W, BOARD_H - kTop);
    lv_obj_set_pos(dialog_, 0, kTop);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_style_pad_all(dialog_, 10, 0);
    lv_obj_remove_flag(dialog_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* name = label(dialog_, title, 1, colors.text);
    lv_obj_set_pos(name, 6, 6);
    lv_obj_t* cancel = button(dialog_, tr(as_int(Text::cancel)), [this] { close_dialog(); }, colors.border, 0xFFFFFF);
    lv_obj_align(cancel, LV_ALIGN_TOP_RIGHT, accept ? -200 : 0, 0);
    if (accept) {
        lv_obj_t* yes = button(dialog_, tr(as_int(Text::save)), std::move(accept), colors.accent, colors.on_accent);
        lv_obj_align(yes, LV_ALIGN_TOP_RIGHT, 0, 0);
    }
    lv_obj_t* body = lv_obj_create(dialog_);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, 996, BOARD_H - kTop - 26 - 56);
    lv_obj_set_pos(body, 0, 56);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);
    return body;
}

// A named field in one of two columns; tapping it opens the keyboard, which covers the lower part.
lv_obj_t* Ui::editor_field(lv_obj_t* body, int cell, const std::string& name, const std::string& value, std::size_t limit, bool number) {
    const Palette& colors = theme(model_.settings.theme);
    const int x = cell % 2 == 0 ? 4 : 500;
    const int y = cell / 2 * 56;
    lv_obj_t* said = label(body, name, 0, colors.muted);
    lv_obj_set_pos(said, x, y + 14);
    lv_obj_t* input = lv_textarea_create(body);
    lv_textarea_set_one_line(input, true);
    lv_textarea_set_max_length(input, static_cast<std::uint32_t>(limit));
    if (number) {
        lv_textarea_set_accepted_chars(input, "0123456789");
    }
    lv_textarea_set_text(input, value.c_str());
    lv_obj_set_size(input, 310, 48);
    lv_obj_set_pos(input, x + 170, y + 2);
    lv_obj_set_style_text_font(input, &synwave_font_latin_m, 0);
    lv_obj_set_style_bg_color(input, lv_color_hex(colors.background), 0);
    lv_obj_set_style_text_color(input, lv_color_hex(colors.text), 0);
    lv_obj_set_style_border_color(input, lv_color_hex(colors.border), 0);
    lv_obj_set_style_pad_ver(input, 9, 0);
    lv_obj_set_scrollbar_mode(input, LV_SCROLLBAR_MODE_OFF);
    bind(input, LV_EVENT_CLICKED, [this, number, body](lv_obj_t* target) { editor_keys(body, target, number); });
    return input;
}

lv_obj_t* Ui::editor_choice(lv_obj_t* body, int cell, const std::string& name, const std::string& options, int chosen) {
    const Palette& colors = theme(model_.settings.theme);
    const int x = cell % 2 == 0 ? 4 : 500;
    const int y = cell / 2 * 56;
    lv_obj_t* said = label(body, name, 0, colors.muted);
    lv_obj_set_pos(said, x, y + 14);
    lv_obj_t* list = lv_dropdown_create(body);
    lv_dropdown_set_options(list, options.c_str());
    lv_dropdown_set_selected(list, static_cast<std::uint32_t>(chosen < 0 ? 0 : chosen));
    lv_obj_set_size(list, 310, 48);
    lv_obj_set_pos(list, x + 170, y + 2);
    lv_obj_set_style_text_font(list, &synwave_font_latin_m, 0);
    lv_obj_set_style_text_font(lv_dropdown_get_list(list), &synwave_font_latin_m, 0);
    lv_dropdown_set_symbol(list, nullptr);
    for (lv_obj_t* part : {list, lv_dropdown_get_list(list)}) {
        lv_obj_set_style_bg_color(part, lv_color_hex(colors.background), 0);
        lv_obj_set_style_text_color(part, lv_color_hex(colors.text), 0);
        lv_obj_set_style_border_color(part, lv_color_hex(colors.border), 0);
        lv_obj_set_style_border_width(part, 2, 0);
    }
    lv_obj_set_style_bg_color(lv_dropdown_get_list(list), lv_color_hex(colors.accent), LV_PART_SELECTED | LV_STATE_CHECKED);
    return list;
}

void Ui::editor_keys(lv_obj_t* body, lv_obj_t* input, bool number) {
    if (dialog_keys_ == nullptr) {
        dialog_keys_ = lv_keyboard_create(dialog_);
        lv_obj_set_size(dialog_keys_, 996, 250);
        lv_obj_align(dialog_keys_, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_text_font(dialog_keys_, &lv_font_montserrat_24, 0);
        bind(dialog_keys_, LV_EVENT_READY, [this, body](lv_obj_t*) { hide_editor_keys(body); });
        bind(dialog_keys_, LV_EVENT_CANCEL, [this, body](lv_obj_t*) { hide_editor_keys(body); });
    }
    lv_keyboard_set_mode(dialog_keys_, number ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(dialog_keys_, input);
    lv_obj_remove_flag(dialog_keys_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_height(body, BOARD_H - kTop - 26 - 56 - 250);
    lv_obj_scroll_to_view(input, LV_ANIM_OFF);
}

void Ui::hide_editor_keys(lv_obj_t* body) {
    if (dialog_keys_ != nullptr) {
        lv_obj_add_flag(dialog_keys_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(body, BOARD_H - kTop - 26 - 56);
    }
}

// Adding a station (id below 0) or changing one. Only what was changed is sent; the server refuses what is wrong.
void Ui::station_window(int id) {
    StreamStation start;
    start.codec = "dab+";
    start.bitrate = 96;
    start.protection = 3;
    start.genre = 0;
    start.language = 10;
    for (const StreamStation& station : model_.streams.stations) {
        if (station.id == id) {
            start = station;
        }
    }
    const bool adding = id < 0;
    lv_obj_t* body = editor_window(adding ? tr(as_int(Text::mx_add)) : tr(as_int(Text::mx_edit)), [this] { submit_station(); });
    editing_ = adding ? StreamStation() : start;
    editing_.id = id;
    const auto words = [this](Text text) { return std::string(tr(as_int(text))); };
    station_fields_[0] = editor_field(body, 0, words(Text::mx_f_name), start.name, 64, false);
    station_fields_[1] = editor_field(body, 1, words(Text::mx_f_url), start.url, 500, false);
    station_fields_[2] = editor_field(body, 2, words(Text::mx_f_label), start.label, 16, false);
    station_fields_[3] = editor_field(body, 3, words(Text::mx_f_text), start.text, 128, false);
    std::string rates;
    int chosen = 0, index = 0;
    for (const int rate : kStationBitrates) {
        rates += (index == 0 ? "" : "\n") + std::to_string(rate);
        chosen = rate == start.bitrate ? index : chosen;
        ++index;
    }
    station_choices_[0] = editor_choice(body, 4, words(Text::mx_f_codec), "DAB+ (AAC)\nDAB (MP2)", start.codec == "dab" ? 1 : 0);
    station_choices_[1] = editor_choice(body, 5, "kbit/s", rates, chosen);
    station_choices_[2] = editor_choice(body, 6, words(Text::mx_f_protection), "1\n2\n3\n4", start.protection - 1);
    station_choices_[3] = editor_choice(body, 7, words(Text::mx_f_language), station_language_options(start.language),
                                        static_cast<int>(station_language_line(start.language)));
    station_fields_[4] = editor_field(body, 8, words(Text::mx_f_short), start.short_label, 8, false);
    station_fields_[5] = editor_field(body, 9, words(Text::mx_f_sid), start.sid, 4, false);
    station_fields_[6] = editor_field(body, 10, words(Text::mx_f_genre), std::to_string(start.genre < 0 ? 0 : start.genre), 2, true);
    station_fields_[7] = editor_field(body, 11, words(Text::mx_f_backup), start.backup_url, 500, false);
    const StreamsView& s = model_.streams;
    const bool modes = !s.modes_dabplus.empty() || !s.modes_dab.empty();
    int lower = modes ? 56 : 0;  // the room of the extra rows
    station_modes_ = nullptr;
    if (modes) {
        station_modes_ = editor_choice(body, 12, words(Text::mx_f_channels), "", 0);
        fill_modes(start);
        bind(station_choices_[0], LV_EVENT_VALUE_CHANGED, [this](lv_obj_t*) { fill_modes(editing_); });
    }
    station_external_[0] = station_external_[1] = station_external_[2] = nullptr;
    if (!s.external_inputs.empty()) {
        const int cell = modes ? 14 : 12;
        const ExternalEncoder external = parse_external(start.external_encoder);
        std::string kinds = words(Text::word_no);
        int picked = 0;
        for (std::size_t i = 0; i < s.external_inputs.size(); ++i) {
            kinds += std::string("\n") + external_name(s.external_inputs[i]);
            picked = s.external_inputs[i] == external.kind ? static_cast<int>(i) + 1 : picked;
        }
        station_external_[0] = editor_choice(body, cell, words(Text::dn_ext_field), kinds, picked);
        station_external_[1] = editor_field(body, cell + 1, words(Text::dn_address), external.address, 15, false);
        station_external_[2] = editor_field(body, cell + 2, words(Text::dn_port), std::to_string(external.port), 5, true);
        lv_obj_t* about = label(body, words(Text::dn_ext_note), 0, theme(model_.settings.theme).muted);
        lv_obj_set_pos(about, 4, (cell / 2 + 2) * 56 + 4);
        lv_obj_set_width(about, 970);
        lv_label_set_long_mode(about, LV_LABEL_LONG_WRAP);
        lower += 168;
    }
    station_encoder_ = nullptr;
    if (!s.encoders.empty()) {
        // the encoders installed; the first line leaves it to the service
        std::string names = words(Text::enc_general);
        int picked = 0;
        for (std::size_t i = 0; i < s.encoders.size(); ++i) {
            names += "\n" + encoder_name(s.encoders[i]);
            picked = s.encoders[i] == start.encoder ? static_cast<int>(i) + 1 : picked;
        }
        station_encoder_ = editor_choice(body, 0, words(Text::mx_f_encoder), names, picked);
        lv_obj_set_pos(station_encoder_, 174, 344 + lower);
        lv_obj_set_pos(lv_obj_get_child(body, lv_obj_get_index(station_encoder_) - 1), 4, 356 + lower);
        lower += 56;
    }
    station_leveller_ = nullptr;
    leveller_list_.clear();
    if (s.leveller) {
        // the levellers that can run, and the one asked for if it cannot; the first line leaves it to the general one
        std::string names = words(Text::lv_general);
        int picked = 0;
        for (const char* kind : kLevellers) {
            const bool can = std::string_view(kind) == "synwave" ? s.leveller_synwave : s.leveller_loudnorm;
            if (!can && start.leveller != kind) {
                continue;
            }
            leveller_list_.emplace_back(kind);
            names += "\n" + leveller_name(kind, model_.settings.language);
            picked = start.leveller == kind ? static_cast<int>(leveller_list_.size()) : picked;
        }
        station_leveller_ = editor_choice(body, 0, words(Text::lv_title), names, picked);
        lv_obj_set_pos(station_leveller_, 174, 344 + lower);
        lv_obj_set_pos(lv_obj_get_child(body, lv_obj_get_index(station_leveller_) - 1), 4, 356 + lower);
        lower += 56;
    }
    station_verify_ = nullptr;
    if (s.tls_switch) {
        const Palette& shades = theme(model_.settings.theme);
        station_verify_ = lv_switch_create(body);
        lv_obj_set_size(station_verify_, 72, 36);
        lv_obj_set_style_bg_color(station_verify_, lv_color_hex(shades.accent), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_pos(station_verify_, 174, 344 + lower);
        if (start.tls_verify) {
            lv_obj_add_state(station_verify_, LV_STATE_CHECKED);
        }
        lv_obj_t* named = label(body, words(Text::mx_f_tls), 0, shades.muted);
        lv_obj_set_pos(named, 260, 342 + lower);
        lv_obj_t* about = label(body, words(Text::mx_tls_hls), 0, shades.muted);
        lv_obj_set_pos(about, 260, 366 + lower);
        lv_obj_set_width(about, 720);
        lv_label_set_long_mode(about, LV_LABEL_LONG_WRAP);
        lower += 72;
    }
    station_enabled_ = lv_switch_create(body);
    lv_obj_set_size(station_enabled_, 72, 36);
    lv_obj_set_style_bg_color(station_enabled_, lv_color_hex(theme(model_.settings.theme).accent), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_pos(station_enabled_, 174, 344 + lower);
    if (start.enabled) {
        lv_obj_add_state(station_enabled_, LV_STATE_CHECKED);
    }
    lv_obj_t* said = label(body, words(Text::mx_f_enabled), 0, theme(model_.settings.theme).muted);
    lv_obj_set_pos(said, 260, 350 + lower);
    stream_check(body, lower);
}

// The address typed is listened to by the server and measured before it is part of the multiplex: meters in the window
// of the station, with the words of where the audio comes from. It ends by itself.
void Ui::stream_check(lv_obj_t* body, int lower) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* check = button(body, tr(as_int(Text::mx_check)), [this, body] {
        hide_editor_keys(body);
        const std::string url = lv_textarea_get_text(station_fields_[1]);
        if (!url.empty() && actions_.stations) {
            const bool unchecked = station_verify_ != nullptr && !lv_obj_has_state(station_verify_, LV_STATE_CHECKED);
            actions_.stations("/api/stations/preview", "{\"url\":" + json::quote(url) + (unchecked ? ",\"tls_verify\":false}" : "}"));
            lv_obj_scroll_to_y(body, LV_COORD_MAX, LV_ANIM_OFF);
        }
    }, colors.surface, colors.text);
    lv_obj_set_style_border_color(check, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(check, 2, 0);
    lv_obj_set_pos(check, 670, 338 + lower);
    if (!model_.streams.switches.preview) {
        lv_obj_add_flag(check, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_size(check, 310, 52);
    const auto heard = [this]() -> const StreamStation* {
        const std::optional<StreamStation>& preview = model_.streams.preview;
        return preview && preview->url == lv_textarea_get_text(station_fields_[1]) ? &*preview : nullptr;
    };
    lv_obj_t* box = lv_obj_create(body);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, 976, LV_SIZE_CONTENT);
    lv_obj_set_pos(box, 4, 396 + lower);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(box, 4, 0);
    lv_obj_t* state = label(body, "", 0, colors.muted);
    lv_obj_set_pos(state, 420, 350 + lower);
    lv_obj_set_width(state, 240);
    lv_label_set_long_mode(state, LV_LABEL_LONG_DOT);
    meter(box, heard, false, dialog_live_, 720);
    meter(box, heard, true, dialog_live_, 720);
    dialog_live_.push_back([this, box, state, heard, colors] {
        const StreamStation* found = heard();
        const bool refused = model_.streams_write == WritePhase::Refused;
        if (found == nullptr) {
            lv_obj_add_flag(box, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(box, LV_OBJ_FLAG_HIDDEN);
        }
        if (found == nullptr && !refused) {
            if (lv_label_get_text(state)[0] != '\0') {
                lv_label_set_text(state, "");
            }
            return;
        }
        const Text source = found == nullptr ? Text::mx_refused : source_text(found->on_air);
        const std::string said = found != nullptr && found->certificate_refused ? std::string(tr(as_int(Text::al_certificate)))
                                 : source == Text::count ? found->on_air : std::string(tr(as_int(source)));
        if (said != lv_label_get_text(state)) {
            lv_label_set_text(state, said.c_str());
        }
        lv_obj_set_style_text_color(state, lv_color_hex(found != nullptr && found->on_air == "main" ? colors.ok : colors.warning), 0);
    });
    dialog_live_.back()();
}

// The channel modes of the codec chosen. The first line leaves it as it is (or to the service, for a new station): it
// sends nothing. A mode is chosen by the person, parametric stereo included.
void Ui::fill_modes(const StreamStation& was) {
    if (station_modes_ == nullptr) {
        return;
    }
    const bool dab = lv_dropdown_get_selected(station_choices_[0]) == 1;
    mode_list_ = dab ? model_.streams.modes_dab : model_.streams.modes_dabplus;
    std::string options = tr(as_int(Text::mx_cm_asis));
    std::uint32_t chosen = 0;
    for (std::size_t i = 0; i < mode_list_.size(); ++i) {
        options += "\n" + std::string(tr(as_int(channel_mode_text(mode_list_[i]))));
        if (mode_list_[i] == was.channel_mode) {
            chosen = static_cast<std::uint32_t>(i + 1);
        }
    }
    lv_dropdown_set_options(station_modes_, options.c_str());
    lv_dropdown_set_selected(station_modes_, chosen);
}

void Ui::submit_station() {
    const bool adding = editing_.id < 0;
    const StreamStation& was = editing_;
    std::string body;
    const auto put = [&body](const char* key, const std::string& literal) {
        body += (body.empty() ? "{\"" : ",\"") + std::string(key) + "\":" + literal;
    };
    const auto typed = [this](int i) { return std::string(lv_textarea_get_text(station_fields_[i])); };
    const std::pair<const char*, const std::string*> texts[] = {
        {"name", &was.name}, {"url", &was.url}, {"label", &was.label}, {"text", &was.text},
        {"short_label", &was.short_label}, {"sid", &was.sid}, {nullptr, nullptr}, {"backup_url", &was.backup_url}};
    for (int i = 0; i < 8; ++i) {
        // an empty field of a new station is left to the server, which makes labels and identifier from the name
        if (texts[i].first != nullptr && (adding ? !typed(i).empty() : typed(i) != *texts[i].second)) {
            put(texts[i].first, json::quote(typed(i)));
        }
    }
    const int genre = std::atoi(typed(6).c_str());
    if (adding || genre != was.genre) {
        put("genre", std::to_string(genre));
    }
    const std::string codec = lv_dropdown_get_selected(station_choices_[0]) == 1 ? "dab" : "dab+";
    const int bitrate = kStationBitrates[lv_dropdown_get_selected(station_choices_[1]) % (sizeof kStationBitrates / sizeof kStationBitrates[0])];
    const int protection = static_cast<int>(lv_dropdown_get_selected(station_choices_[2])) + 1;
    const int language = station_language_code(lv_dropdown_get_selected(station_choices_[3]), was.language);
    const bool enabled = lv_obj_has_state(station_enabled_, LV_STATE_CHECKED);
    if (adding || codec != was.codec) {
        put("codec", json::quote(codec));
    }
    if (station_modes_ != nullptr) {
        const std::size_t mode = lv_dropdown_get_selected(station_modes_);
        if (mode > 0 && mode <= mode_list_.size() && (adding || mode_list_[mode - 1] != was.channel_mode)) {
            put("channel_mode", json::quote(mode_list_[mode - 1]));
        }
    }
    if (station_external_[0] != nullptr) {
        const std::size_t picked = lv_dropdown_get_selected(station_external_[0]);
        ExternalEncoder external;
        if (picked > 0 && picked <= model_.streams.external_inputs.size()) {
            external.kind = model_.streams.external_inputs[picked - 1];
            external.address = lv_textarea_get_text(station_external_[1]);
            external.port = std::atoi(lv_textarea_get_text(station_external_[2]));
        }
        const std::string literal = external_literal(external);
        if (adding ? !literal.empty() : literal != was.external_encoder) {
            put("external_encoder", json::quote(literal));
        }
    }
    if (station_encoder_ != nullptr) {
        const std::size_t picked = lv_dropdown_get_selected(station_encoder_);
        const std::string asked = picked > 0 && picked <= model_.streams.encoders.size() ? model_.streams.encoders[picked - 1] : std::string();
        // an encoder asked for that is not installed now is left as it is
        bool offered = was.encoder.empty();
        for (const std::string& name : model_.streams.encoders) {
            offered = offered || name == was.encoder;
        }
        if (adding ? !asked.empty() : asked != was.encoder && (offered || picked > 0)) {
            put("encoder", json::quote(asked));
        }
    }
    if (station_leveller_ != nullptr) {
        const std::size_t picked = lv_dropdown_get_selected(station_leveller_);
        const std::string asked = picked > 0 && picked <= leveller_list_.size() ? leveller_list_[picked - 1] : std::string();
        if (adding ? !asked.empty() : asked != was.leveller) {
            put("leveller", json::quote(asked));
        }
    }
    if (adding || bitrate != was.bitrate) {
        put("bitrate_kbps", std::to_string(bitrate));
    }
    if (adding || protection != was.protection) {
        put("protection", std::to_string(protection));
    }
    if (adding || language != was.language) {
        put("language", std::to_string(language));
    }
    if (station_verify_ != nullptr) {
        const bool verify = lv_obj_has_state(station_verify_, LV_STATE_CHECKED);
        if (adding ? !verify : verify != was.tls_verify) {
            put("tls_verify", verify ? "true" : "false");
        }
    }
    if (adding || enabled != was.enabled) {
        put("enabled", enabled ? "true" : "false");
    }
    if (body.empty()) {
        close_dialog();
        return;
    }
    stations_order(adding ? std::string("/api/stations") : "/api/stations/" + std::to_string(was.id), body + "}", Text::mx_q_apply);
}

// The functions of the editor the server keeps on or off, for everybody who edits this multiplex.
void Ui::switches_window() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* body = editor_window(tr(as_int(Text::mx_functions)), {});
    lv_obj_t* note = label(body, tr(as_int(Text::mx_functions_note)), 0, colors.muted);
    lv_obj_set_pos(note, 4, 4);
    lv_obj_set_width(note, 976);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    int cell = 0;
    for (const StationSwitch& one : kStationSwitches) {
        const bool on = model_.streams.switches.*one.on;
        const std::string words = std::string(tr(as_int(one.name))) + ": " + tr(as_int(on ? Text::mx_fn_on : Text::mx_fn_off));
        lv_obj_t* key = button(body, words, [this, name = one.key, on] {
            stations_order("/api/stations/switches", "{\"" + std::string(name) + "\":" + (on ? "false}" : "true}"), Text::mx_q_apply);
        }, on ? colors.accent : colors.surface, on ? colors.on_accent : colors.text);
        lv_obj_set_style_border_color(key, lv_color_hex(colors.accent), 0);
        lv_obj_set_style_border_width(key, 2, 0);
        lv_obj_set_size(key, 484, 56);
        lv_obj_set_pos(key, cell % 2 == 0 ? 4 : 496, 64 + cell / 2 * 66);
        ++cell;
    }
}

// The loudness leveller of the whole multiplex; a station can still ask for its own.
void Ui::leveller_window() {
    const Palette& colors = theme(model_.settings.theme);
    const StreamsView& s = model_.streams;
    if (!s.leveller) {
        return;
    }
    lv_obj_t* body = editor_window(tr(as_int(Text::lv_title)), {});
    int row_at = 0;
    for (const char* kind : {"", "synwave", "loudnorm"}) {
        const std::string name = kind;
        const bool can = name.empty() || (name == "synwave" ? s.leveller_synwave : s.leveller_loudnorm);
        const bool chosen = *s.leveller == name;
        std::string words = name.empty() ? std::string(tr(as_int(Text::enc_general))) : leveller_name(name, model_.settings.language);
        if (!can) {
            words += std::string(" (") + tr(as_int(Text::lv_missing)) + ")";
        }
        lv_obj_t* key = button(body, words, [this, name] {
            stations_order("/api/stations/leveller", "{\"leveller\":" + json::quote(name) + "}", Text::mx_q_apply);
        }, chosen ? colors.accent : colors.surface, chosen ? colors.on_accent : colors.text);
        lv_obj_set_style_border_color(key, lv_color_hex(colors.accent), 0);
        lv_obj_set_style_border_width(key, 2, 0);
        lv_obj_set_size(key, 640, 56);
        lv_obj_set_pos(key, 4, 4 + row_at * 66);
        if (!can) {
            lv_obj_add_state(key, LV_STATE_DISABLED);
        }
        ++row_at;
    }
}

void Ui::ensemble_window() {
    const StreamsView& s = model_.streams;
    lv_obj_t* body = editor_window(tr(as_int(Text::ensemble)), [this] {
        const char* const keys[] = {"label", "short_label", "id", "ecc"};
        std::string out = "{";
        for (int i = 0; i < 4; ++i) {
            out += (i == 0 ? "\"" : ",\"") + std::string(keys[i]) + "\":" + json::quote(lv_textarea_get_text(station_fields_[i]));
        }
        stations_order("/api/stations/ensemble", out + "}", Text::mx_q_apply);
    });
    station_fields_[0] = editor_field(body, 0, tr(as_int(Text::mx_f_label)), s.ensemble, 16, false);
    station_fields_[1] = editor_field(body, 1, tr(as_int(Text::mx_f_short)), s.ensemble_short, 8, false);
    station_fields_[2] = editor_field(body, 2, "EId", s.eid, 4, false);
    station_fields_[3] = editor_field(body, 3, "ECC", s.ecc, 2, false);
}

// Whole multiplexes: keep the one in use under a name, load, copy or delete a saved one, or start an empty one.
void Ui::saved_window() {
    const Palette& colors = theme(model_.settings.theme);
    const StreamsView& s = model_.streams;
    lv_obj_t* body = editor_window(tr(as_int(Text::mx_saved_list)), {});
    lv_obj_t* name = editor_field(body, 0, tr(as_int(Text::mx_f_name)), s.setup, 32, false);
    lv_obj_t* keep = button(body, tr(as_int(Text::mx_save_as)), [this, name] {
        const std::string typed = lv_textarea_get_text(name);
        if (typed.empty()) {
            return;
        }
        bool exists = false;
        for (const SavedMultiplex& item : model_.streams.saved) {
            exists = exists || item.name == typed;
        }
        stations_order("/api/stations/setups",
                       "{\"action\":\"save\",\"name\":" + json::quote(typed) + (exists ? ",\"overwrite\":true}" : "}"), Text::mx_q_save);
    }, colors.accent, colors.on_accent);
    lv_obj_set_pos(keep, 500, 2);
    lv_obj_t* empty = button(body, tr(as_int(Text::mx_new)), [this] {
        stations_order("/api/stations/setups", "{\"action\":\"new\"}", Text::mx_q_new);
    }, colors.surface, colors.text);
    lv_obj_set_pos(empty, 760, 2);
    int y = 70;
    if (s.saved.empty()) {
        lv_obj_set_pos(label(body, tr(as_int(Text::mx_no_saved)), 0, colors.muted), 4, y);
    }
    for (const SavedMultiplex& item : s.saved) {
        lv_obj_t* said = label(body, item.name + "   " + std::to_string(item.used_cu) + " CU", 1, item.name == s.setup ? colors.ok : colors.text);
        as_data(said);
        lv_label_set_long_mode(said, LV_LABEL_LONG_DOT);
        lv_obj_set_width(said, 440);
        lv_obj_set_pos(said, 4, y + 14);
        const std::string quoted = json::quote(item.name);
        const std::string copy = json::quote(item.name.substr(0, 30) + " 2");
        const struct {
            Text words;
            std::string body;
            Text question;
            int x;
        } orders[] = {{Text::mx_load, "{\"action\":\"load\",\"name\":" + quoted + "}", Text::mx_q_load, 460},
                      {Text::mx_copy, "{\"action\":\"duplicate\",\"name\":" + quoted + ",\"to\":" + copy + "}", Text::mx_q_save, 640},
                      {Text::mx_delete, "{\"action\":\"delete\",\"name\":" + quoted + "}", Text::mx_q_delete, 820}};
        for (const auto& one : orders) {
            lv_obj_t* object = button(body, tr(as_int(one.words)), [this, send = one.body, question = one.question] {
                stations_order("/api/stations/setups", send, question);
            }, colors.surface, colors.text);
            lv_obj_set_size(object, 164, 52);
            lv_obj_set_pos(object, one.x, y);
        }
        y += 62;
    }
}

}  // namespace synwave::hmi
