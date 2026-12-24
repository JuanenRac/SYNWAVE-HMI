// =============================================================================
// SYNWAVE - main/ui_lists.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The lists read a page at a time (stations, audio inputs and, over USB, alarms), signing in with a PIN and the setup
// assistant. Who may change something is decided by the server; the screen only offers it. Nothing here arms.
#include <array>

#include "screen_text.hpp"
#include "themes.hpp"
#include "ui.hpp"
#include "wave.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);
LV_FONT_DECLARE(synwave_font_names);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

// Words of the server (names, states) are Latin text in every language of the screen.
void as_data(lv_obj_t* object) { lv_obj_set_style_text_font(object, &synwave_font_latin_s, 0); }

struct Choice {
    const char* code;
    Text word;
};
constexpr std::array<Choice, 4> kSources{{{"auto", Text::src_auto},
                                          {"primary", Text::src_primary},
                                          {"backup", Text::src_backup},
                                          {"emergency", Text::src_emergency}}};

}  // namespace

void Ui::list_rows(ListKind kind) {
    const Palette& colors = theme(model_.settings.theme);
    if (model_.list_state == ListState::Unavailable) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    if (model_.list_state != ListState::Ready || model_.list.kind != kind) {
        note(tr(as_int(Text::list_waiting)), colors.muted);
        return;
    }
    if (model_.list.total == 0) {
        note(tr(as_int(Text::list_empty)), colors.muted);
        return;
    }
    const bool stations = kind == ListKind::Stations;
    if (stations && model_.list_usb) {
        note(tr(as_int(Text::usb_read_only)), colors.muted);
    }
    if (stations && !model_.list_usb && model_.pin_mode && model_.user.empty()) {
        note(tr(as_int(Text::sign_to_change)), colors.warning);
    } else if (stations && !model_.list_usb && !model_.code_set && model_.user.empty()) {
        code_line(content_);
    }
    const bool may = !model_.list_usb && model_.may_programme && (!model_.user.empty() || (!model_.pin_mode && model_.code_set)) &&
                     model_.write != WritePhase::Sending;
    for (const ListRow& item : model_.list.rows) {
        lv_obj_t* box = card("", item.level == 2 ? colors.danger : (item.level == 1 ? colors.warning : colors.border));
        as_data(label(box, item.title + "   " + item.text, 0, colors.text));
        lv_obj_t* state = row(box);
        if (stations) {
            label(state, tr(as_int(Text::list_in_use)), 0, colors.muted);
        }
        as_data(label(state, item.state, 0, item.level == 2 ? colors.danger : (item.level == 1 ? colors.warning : colors.muted)));
        if (!stations || model_.list_usb) {
            continue;
        }
        lv_obj_t* choices = row(box);
        for (const Choice& source : kSources) {
            const bool here = item.chosen == source.code;
            lv_obj_t* choice = button(
                choices, tr(as_int(source.word)),
                [this, program = item.id, code = std::string(source.code)] {
                    pending_key_ = program;
                    pending_literal_ = code;
                    protect(Question::Source);
                },
                here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
            lv_obj_set_style_pad_ver(choice, 8, 0);
            lv_obj_set_style_border_width(choice, 1, 0);
            lv_obj_set_style_border_color(choice, lv_color_hex(colors.border), 0);
            if (!may || here) {
                lv_obj_add_state(choice, LV_STATE_DISABLED);
            }
        }
    }
    const std::size_t shown = model_.list.rows.size();
    if (model_.list.total <= shown && list_offset_ == 0) {
        return;
    }
    lv_obj_t* pager = row(content_);
    lv_obj_t* previous = button(
        pager, tr(as_int(Text::list_prev)),
        [this] {
            open_list(list_offset_ >= kScreenRows ? list_offset_ - kScreenRows : 0);
            build_page();
        },
        colors.surface, colors.text);
    if (list_offset_ == 0) {
        lv_obj_add_state(previous, LV_STATE_DISABLED);
    }
    label(pager,
          std::to_string(model_.list.offset + (shown == 0 ? 0 : 1)) + " - " + std::to_string(model_.list.offset + shown) +
              " / " + std::to_string(model_.list.total),
          0, colors.muted);
    lv_obj_t* next = button(
        pager, tr(as_int(Text::list_next)),
        [this] {
            open_list(list_offset_ + kScreenRows);
            build_page();
        },
        colors.surface, colors.text);
    if (model_.list.offset + shown >= model_.list.total) {
        lv_obj_add_state(next, LV_STATE_DISABLED);
    }
}

void Ui::build_stations() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* tabs = row(content_);
    for (const bool inputs : {false, true}) {
        const bool here = !streams_tab_ && inputs_tab_ == inputs;
        button(tabs, tr(as_int(inputs ? Text::tab_inputs : Text::tab_stations)), [this, inputs] { show_stations(inputs); },
               here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
    }
    button(tabs, tr(as_int(Text::tab_streaming)), [this] { show_streams(); }, streams_tab_ ? colors.accent : colors.surface,
           streams_tab_ ? colors.on_accent : colors.text);
    if (streams_tab_) {
        build_streams();
        return;
    }
    if (!inputs_tab_ && (model_.write == WritePhase::Refused)) {
        note(std::string(tr(as_int(Text::sign_failed))) + " " + model_.write_why, colors.danger);
    }
    list_rows(inputs_tab_ ? ListKind::Inputs : ListKind::Stations);
}

std::string Ui::station_alarm_words(const StationAlarm& alarm) const {
    const Text word = station_alarm_text(alarm.code);
    return word == Text::count ? alarm.code : std::string(tr(as_int(word)));
}

// One side of the audio of a station: its letter, the bar at the RMS level and the peak in figures.
void Ui::meter(lv_obj_t* parent, std::size_t at, bool right) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* holder = row(parent);
    lv_obj_set_flex_flow(holder, LV_FLEX_FLOW_ROW);
    as_data(label(holder, right ? "R" : "L", 0, colors.muted));
    lv_obj_t* bar = lv_bar_create(holder);
    lv_obj_set_height(bar, 16);
    lv_obj_set_flex_grow(bar, 1);
    lv_bar_set_range(bar, 0, 100);
    lv_obj_set_style_radius(bar, 3, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, lv_color_hex(colors.background), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_t* said = label(holder, "-", 0, colors.text);
    as_data(said);
    lv_obj_set_width(said, 130);
    live_.push_back([this, bar, said, at, right, &colors] {
        if (at >= model_.streams.stations.size()) {
            return;
        }
        const StreamStation& station = model_.streams.stations[at];
        const std::optional<float>& rms = right ? station.rms_right : station.rms_left;
        const std::optional<float>& peak = right ? station.peak_right : station.peak_left;
        const std::uint32_t color = peak && *peak >= -1.0f ? colors.danger : (peak && *peak >= -6.0f ? colors.warning : colors.ok);
        lv_bar_set_value(bar, meter_of(rms), LV_ANIM_OFF);
        lv_obj_set_style_bg_color(bar, lv_color_hex(color), LV_PART_INDICATOR);
        const std::string words = peak ? wave::number(*peak, 1) + " dBFS" : std::string(tr(as_int(Text::stream_no_level)));
        if (words != lv_label_get_text(said)) {
            lv_obj_set_style_text_font(said, peak ? &synwave_font_latin_s : lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
            lv_label_set_text(said, words.c_str());
        }
    });
    live_.back()();
}

// The DAB+ streaming stations, only shown: they are added and changed in Studio.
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
    note(tr(as_int(Text::stream_software)), colors.muted);
    lv_obj_t* head = card(tr(as_int(Text::ensemble)), s.alarms.empty() ? colors.border : colors.danger);
    const auto said = [this, head, &colors](Text name, const std::string& value) {
        line(head, tr(as_int(name)), value.empty() ? std::string("-") : value, colors.text);
        as_data(lv_obj_get_child(lv_obj_get_child(head, -1), 1));
    };
    said(Text::w_label, s.ensemble);
    said(Text::w_block, s.block);
    said(Text::w_capacity, s.used_cu < 0 || s.total_cu < 0 ? std::string() : std::to_string(s.used_cu) + " / " + std::to_string(s.total_cu) + " CU");
    // a state the screen knows is said in its language; another one as the server writes it
    const Text chain = chain_text(s.chain);
    if (chain == Text::count) {
        said(Text::mux_name, s.chain);
    } else {
        line(head, tr(as_int(Text::mux_name)), tr(as_int(chain)), s.chain == "running" ? colors.text : colors.warning);
    }
    for (const StationAlarm& alarm : s.alarms) {
        label(head, station_alarm_words(alarm), 0, alarm.critical ? colors.danger : colors.warning);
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
        as_data(label(top, station.name, 0, colors.text));
        const Text source = source_text(station.on_air);
        label(top, source == Text::count ? station.on_air : std::string(tr(as_int(source))), 0,
              station.on_air == "main" ? colors.ok : (station.on_air == "off" ? colors.muted : colors.warning));
        if (!station.enabled) {
            label(top, tr(as_int(Text::st_disabled)), 0, colors.muted);
        }
        if (!station.title.empty()) {
            lv_obj_t* title = label(box, station.title, 0, colors.muted);
            as_data(title);
            lv_label_set_long_mode(title, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(title, LV_PCT(100));
        }
        meter(box, at, false);
        meter(box, at, true);
        if (!station.alarms.empty()) {
            lv_obj_t* alarms = row(box);
            for (const StationAlarm& alarm : station.alarms) {
                label(alarms, station_alarm_words(alarm), 0, alarm.critical ? colors.danger : colors.warning);
            }
        }
    }
}

void Ui::build_account() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = card(tr(as_int(Text::user_title)), colors.border);
    lv_obj_t* line = row(box);
    if (!model_.user.empty()) {
        as_data(label(line, model_.user, 0, colors.text));
        button(line, tr(as_int(Text::sign_out)), [this] { actions_.sign_out(); }, colors.surface, colors.text);
        label(line, std::string(tr(as_int(Text::lock_after))) + " " + std::to_string(model_.idle_s / 60) + " min", 0, colors.muted);
    } else {
        for (const bool set : {false, true}) {
            lv_obj_t* open = button(line, tr(as_int(set ? Text::pin_set : Text::sign_in)), [this, set] { account_window(set); },
                                    colors.surface, colors.text);
            lv_obj_set_style_border_width(open, 1, 0);
            lv_obj_set_style_border_color(open, lv_color_hex(colors.border), 0);
            if (!model_.can_sign_in || model_.account == AccountNote::Busy) {
                lv_obj_add_state(open, LV_STATE_DISABLED);
            }
        }
    }
    const Text why = !model_.can_sign_in                   ? Text::sign_https
                     : model_.account == AccountNote::Failed ? Text::sign_failed
                     : model_.account == AccountNote::Wait   ? Text::sign_wait
                     : model_.account == AccountNote::Off    ? Text::sign_off
                     : model_.account == AccountNote::Saved  ? Text::pin_saved
                                                             : Text::count;
    if (why != Text::count) {
        lv_obj_t* said = label(box, tr(as_int(why)), 0, model_.account == AccountNote::Saved ? colors.ok : colors.warning);
        lv_label_set_long_mode(said, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(said, LV_PCT(100));
    }
}

// The name, the password when a PIN is being set, the PIN and, then, the one-time code of a person with two-step sign
// in; the keyboard covers the lower part.
void Ui::account_window(bool set) {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    dialog_ = lv_obj_create(lv_screen_active());
    lv_obj_set_size(dialog_, 1024, 600);
    lv_obj_set_pos(dialog_, 0, 0);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_style_pad_all(dialog_, 16, 0);
    lv_obj_remove_flag(dialog_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* keys = lv_keyboard_create(dialog_);
    lv_obj_set_size(keys, 988, 270);
    lv_obj_align(keys, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(keys, &lv_font_montserrat_24, 0);

    const Text names[4] = {Text::user_name, Text::password_word, Text::pin_word, Text::code_2fa};
    int at = 0;
    for (int i = 0; i < 4; ++i) {
        account_fields_[i] = nullptr;
        if ((i == 1 || i == 3) && !set) {
            continue;
        }
        lv_obj_t* name = label(dialog_, tr(as_int(names[i])), 0, colors.text);
        lv_obj_set_pos(name, 20, 14 + at * 56);
        lv_obj_t* input = lv_textarea_create(dialog_);
        lv_textarea_set_one_line(input, true);
        lv_textarea_set_max_length(input, i == 0 ? 32 : (i == 1 ? 128 : (i == 2 ? 12 : 32)));
        lv_obj_set_size(input, 330, 48);
        lv_obj_set_pos(input, 360, 4 + at * 56);
        lv_obj_set_style_text_font(input, &synwave_font_latin_m, 0);
        if (i == 1 || i == 2) {
            lv_textarea_set_password_mode(input, true);
            lv_obj_set_pos(eye(dialog_, input), 698, 4 + at * 56);
        }
        if (i == 2) {
            lv_textarea_set_accepted_chars(input, "0123456789");
        }
        bind(input, LV_EVENT_CLICKED, [keys, i](lv_obj_t* target) {
            lv_keyboard_set_mode(keys, i == 2 ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_LOWER);
            lv_keyboard_set_textarea(keys, target);
        });
        account_fields_[i] = input;
        ++at;
    }
    lv_keyboard_set_mode(keys, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(keys, account_fields_[0]);
    bind(keys, LV_EVENT_CANCEL, [this](lv_obj_t*) { close_dialog(); });
    account_note_ = label(dialog_, "", 0, colors.danger);
    lv_obj_set_pos(account_note_, 20, set ? 236 : 190);
    lv_obj_t* cancel = button(dialog_, tr(as_int(Text::cancel)), [this] { close_dialog(); }, colors.border, 0xFFFFFF);
    lv_obj_set_pos(cancel, 780, 10);
    lv_obj_t* accept = button(dialog_, tr(as_int(set ? Text::save : Text::sign_in)), [this, set] { submit_account(set); },
                              colors.accent, colors.on_accent);
    lv_obj_set_pos(accept, 780, 90);
}

// The shape is checked here only to spare a request; the server is the one that checks the PIN.
void Ui::submit_account(bool set) {
    const auto value = [this](int i) {
        return account_fields_[i] == nullptr ? std::string() : std::string(lv_textarea_get_text(account_fields_[i]));
    };
    const std::string user = value(0);
    const std::string pin = value(2);
    if (user.empty() || !valid_pin(pin) || (set && value(1).empty())) {
        lv_label_set_text(account_note_, tr(as_int(Text::bad_value)));
        return;
    }
    if (set) {
        actions_.set_pin(user, value(1), pin, value(3));
    } else {
        actions_.sign_in(user, pin);
    }
    // the fields, and what they held, go with the window
    close_dialog();
}

// Language, network, server, technician code, a look at the equipment, done. It writes nothing to the equipment and
// is left and taken up again at will; the request to mute stays on the bar.
void Ui::build_setup() {
    const Palette& colors = theme(model_.settings.theme);
    const int step = model_.settings.setup_step;
    const Text titles[kSetupSteps] = {Text::language,  Text::nav_network, Text::nav_server,
                                      Text::word_protected, Text::setup_check, Text::setup_title};
    note(std::string(tr(as_int(titles[step]))) + "   " + std::to_string(step + 1) + " / " + std::to_string(kSetupSteps),
         colors.text);
    lv_obj_t* moves = row(content_);
    lv_obj_t* back = button(moves, tr(as_int(Text::setup_back)), [this, step] { actions_.set_setup_step(step - 1); },
                            colors.surface, colors.text);
    if (step == 0) {
        lv_obj_add_state(back, LV_STATE_DISABLED);
    }
    lv_obj_t* next = button(moves, tr(as_int(Text::list_next)), [this, step] { actions_.set_setup_step(step + 1); },
                            colors.accent, colors.on_accent);
    if (step + 1 >= kSetupSteps) {
        lv_obj_add_state(next, LV_STATE_DISABLED);
    }
    switch (step) {
        case 0: {
            lv_obj_t* languages = row(content_);
            for (int i = 0; i < static_cast<int>(kLanguages.size()); ++i) {
                const bool here = model_.settings.language == i;
                lv_obj_t* item = button(languages, kLanguageNames[static_cast<std::size_t>(i)], [this, i] { actions_.set_language(i); },
                                        here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
                lv_obj_set_style_text_font(lv_obj_get_child(item, 0), &synwave_font_names, 0);
                lv_obj_set_width(item, 180);
            }
            break;
        }
        case 1: build_wifi(); break;
        case 2: build_server(); break;
        case 3: code_line(content_); break;
        case 4: {
            if (!server_page()) {
                break;
            }
            if (model_.detail.blockers.empty()) {
                note(model_.detail.tx_state, colors.text);
            }
            for (const std::string& blocker : model_.detail.blockers) {
                note(condition_text(blocker, model_.settings.language), colors.warning);
            }
            note(std::string(tr(as_int(Text::nav_alarms))) + ": " + std::to_string(model_.detail.active_alarms), colors.text);
            break;
        }
        default: note(tr(as_int(Text::setup_done)), colors.ok); break;
    }
}

}  // namespace synwave::hmi
