// =============================================================================
// SYNWAVE - main/ui_data.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The pages that show what the network server reports (transmitter, audio, DAB, RDS, alarms) and the system page.
// Only the equipment settings write to the server, after the technician code and a confirmation. What the server does not report is said to be missing.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>

#include "config_form.hpp"
#include "readings_view.hpp"
#include "screen_text.hpp"
#include "themes.hpp"
#include "ui.hpp"

#include <memory>

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);
LV_FONT_DECLARE(synwave_font_latin_l);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

// The points of a spectrum side by side without gaps, so that the area under it is filled.
void filled(lv_obj_t* chart) {
    lv_obj_set_style_pad_column(chart, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_column(chart, 0, LV_PART_ITEMS);
    lv_obj_set_style_radius(chart, 0, LV_PART_ITEMS);
}

// Words of the server (states, codes, settings) are Latin text in every language of the screen.
void as_data(lv_obj_t* object) { lv_obj_set_style_text_font(object, &synwave_font_latin_s, 0); }

std::uint32_t severity_color(const Palette& colors, const std::string& severity) {
    if (severity == "CRITICAL" || severity == "ERROR") {
        return colors.danger;
    }
    return severity == "WARNING" ? colors.warning : colors.border;
}

}  // namespace

void Ui::note(const std::string& value, std::uint32_t color) {
    lv_obj_t* object = label(content_, value, 0, color);
    lv_label_set_long_mode(object, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(object, LV_PCT(100));
}

lv_obj_t* Ui::card(const std::string& title, std::uint32_t edge) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = lv_obj_create(content_);
    lv_obj_set_size(box, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(box, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(box, lv_color_hex(edge), 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_all(box, 14, 0);
    lv_obj_set_style_pad_row(box, 8, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    if (!title.empty()) {
        label(box, title, 1, colors.text);
        lv_obj_t* mark = lv_obj_create(box);
        lv_obj_set_size(mark, 40, 3);
        lv_obj_set_style_border_width(mark, 0, 0);
        lv_obj_set_style_radius(mark, 1, 0);
        lv_obj_set_style_bg_color(mark, lv_color_hex(colors.accent), 0);
    }
    return box;
}

void Ui::line(lv_obj_t* parent, const std::string& name, const std::string& value, std::uint32_t color) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* holder = row(parent);
    lv_obj_set_flex_flow(holder, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(holder, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t* left = label(holder, name, 0, colors.muted);
    lv_label_set_long_mode(left, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(left, LV_PCT(45));
    lv_obj_t* right = label(holder, value, 0, color);
    lv_label_set_long_mode(right, LV_LABEL_LONG_WRAP);
    lv_obj_set_flex_grow(right, 1);
}

// One reading of the first page: its name, its value and what has to be said about it. A missing one is a dash.
void Ui::reading_tile(lv_obj_t* parent, const char* id, Text short_name) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = lv_obj_create(parent);
    for (std::size_t at = 0; at < kMainCount; ++at) {
        if (std::string_view(kMainQuantities[at]) == id) {
            // a touch on a main reading opens its chart
            bind(box, LV_EVENT_CLICKED, [this, at](lv_obj_t*) { show_history(at, history_span_); });
        }
    }
    lv_obj_set_size(box, 189, 108);
    lv_obj_set_style_bg_color(box, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_color(box, lv_color_hex(colors.border), 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_radius(box, 8, 0);
    lv_obj_set_style_pad_all(box, 6, 0);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    const auto one_line = [](lv_obj_t* object) {
        lv_label_set_long_mode(object, LV_LABEL_LONG_DOT);
        lv_obj_set_size(object, LV_PCT(100), lv_font_get_line_height(lv_obj_get_style_text_font(object, LV_PART_MAIN)));
    };
    lv_obj_t* name = label(box, tr(as_int(short_name)), 0, colors.muted);
    // a short name, on one or two lines
    lv_label_set_long_mode(name, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(name, LV_PCT(100));
    lv_obj_align(name, LV_ALIGN_TOP_LEFT, 0, -3);
    lv_obj_t* value = label(box, "", 1, colors.text);
    live(value, [this, id, value, &colors] {
        const std::string words = tile_of(model_.detail, id, model_.settings.language).value;
        // the largest figures that fit
        const auto fits = [&words](const lv_font_t* font) {
            lv_point_t size;
            lv_text_get_size(&size, words.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            return size.x <= 174;
        };
        lv_obj_set_style_text_font(value,
                                   fits(&lv_font_montserrat_32)   ? &lv_font_montserrat_32
                                   : fits(&lv_font_montserrat_24) ? &lv_font_montserrat_24
                                                                  : &synwave_font_latin_s,
                                   0);
        return std::make_pair(words, colors.text);
    });
    lv_obj_align(value, LV_ALIGN_TOP_LEFT, 0, 41);
    lv_obj_t* said = label(box, "", 0, colors.warning);
    one_line(said);
    live(said, [this, id, &colors] {
        // the dash already says that there is no reading
        if (readings_of(model_.detail, id).empty()) {
            return std::make_pair(std::string(), colors.muted);
        }
        Tile tile = tile_of(model_.detail, id, model_.settings.language);
        // one word for simulated: the long one does not fit in a tile
        const std::string longer = tr(as_int(Text::simulated));
        const std::size_t at = tile.note.find(longer);
        if (at != std::string::npos) {
            tile.note.replace(at, longer.size(), tr(as_int(Text::tile_simulated)));
        }
        return std::make_pair(tile.note, tile.warn ? colors.warning : colors.muted);
    });
    lv_obj_align(said, LV_ALIGN_BOTTOM_LEFT, 0, 2);
}

// The main readings of the equipment, on the first page, by area as in Studio.
void Ui::build_tiles() {
    const Palette& colors = theme(model_.settings.theme);
    const int language = model_.settings.language;
    struct Area {
        std::string title;
        std::array<std::pair<const char*, Text>, 4> readings;
    };
    const Area areas[] = {
        {group_name("pa", language), {{{"pa.forward_power", Text::tile_fwd}, {"pa.reflected_power", Text::tile_ref}, {"pa.vswr", Text::tile_vswr}, {"pa.module_temperature", Text::tile_temp}}}},
        {group_name("psu", language), {{{"supply.input_voltage", Text::tile_vin}, {"supply.input_current", Text::tile_iin}, {"supply.total_power", Text::tile_load}, {"pa.drain_voltage", Text::tile_drain}}}},
        {"FM", {{{"frequency.carrier", Text::tile_carrier}, {"frequency.reference_error", Text::tile_referr}, {"fm.deviation_peak", Text::tile_peak}, {"fm.pilot_deviation", Text::tile_pilot}}}},
        {"DAB / ETI / EDI", {{{"dab.capacity_used", Text::tile_cu}, {"dab.lost_frames", Text::tile_eti}, {"dab.edi_lost_packets", Text::tile_edi}, {"dab.mer", Text::tile_mer}}}},
    };
    lv_obj_t* grid = row(content_);
    lv_obj_set_style_pad_column(grid, 8, 0);
    lv_obj_set_style_pad_row(grid, 6, 0);
    for (const Area& area : areas) {
        lv_obj_t* box = lv_obj_create(grid);
        lv_obj_set_size(box, 410, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(box, lv_color_hex(colors.surface), 0);
        lv_obj_set_style_border_color(box, lv_color_hex(colors.accent), 0);
        lv_obj_set_style_border_width(box, 3, 0);
        lv_obj_set_style_border_side(box, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_radius(box, 10, 0);
        lv_obj_set_style_pad_all(box, 8, 0);
        lv_obj_set_style_pad_top(box, 4, 0);
        lv_obj_set_style_pad_row(box, 6, 0);
        lv_obj_set_style_pad_column(box, 6, 0);
        lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t* title = label(box, area.title, 0, colors.text);
        lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
        lv_obj_set_size(title, LV_PCT(100), lv_font_get_line_height(lv_obj_get_style_text_font(title, LV_PART_MAIN)));
        for (const auto& reading : area.readings) {
            reading_tile(box, reading.first, reading.second);
        }
    }
}

// One reading as a tile: its name, its value in large figures as it arrives and what has to be said about it.
void Ui::reading_box(lv_obj_t* parent, const Reading& reading) {
    const Palette& colors = theme(model_.settings.theme);
    const std::string id = reading.id;
    const std::string instance = reading.instance;
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_set_size(box, 260, LV_SIZE_CONTENT);
    lv_obj_set_style_min_height(box, 124, 0);
    lv_obj_set_style_bg_color(box, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(box, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(box, 3, 0);
    lv_obj_set_style_border_side(box, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_all(box, 10, 0);
    lv_obj_set_style_pad_row(box, 6, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    const auto wrapped = [](lv_obj_t* object) {
        lv_label_set_long_mode(object, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(object, LV_PCT(100));
    };
    wrapped(label(box, quantity_name(id, model_.settings.language) + (instance.empty() ? "" : "  " + instance), 0, colors.muted));
    const auto found = [this, id, instance]() -> const Reading* {
        for (const Reading& r : model_.detail.readings) {
            if (r.id == id && r.instance == instance) {
                return &r;
            }
        }
        return nullptr;
    };
    lv_obj_t* value = label(box, "-", 1, colors.text);
    wrapped(value);
    live(value, [this, value, found, &colors] {
        const Reading* r = found();
        const std::string words = r == nullptr ? std::string("-") : reading_value(*r, model_.settings.language);
        // the large figures of LVGL have only ASCII and the degree sign; anything else in the fonts of the screen
        bool plain_figures = r == nullptr || !r->flag;
        for (const char c : words) {
            const auto byte = static_cast<unsigned char>(c);
            plain_figures = plain_figures && (byte < 0x80 || byte == 0xC2 || byte == 0xB0);
        }
        lv_obj_set_style_text_font(value, plain_figures ? &lv_font_montserrat_32 : font_of_screen(1), 0);
        return std::make_pair(words, r != nullptr && r->quality == "VALID" ? colors.text : colors.warning);
    });
    lv_obj_t* said = label(box, "", 0, colors.warning);
    wrapped(said);
    live(said, [this, found, &colors] {
        const int language = model_.settings.language;
        const Reading* r = found();
        if (r == nullptr) {
            return std::make_pair(std::string(tr(as_int(Text::not_reported))), colors.warning);
        }
        std::string note = reading_note(*r, language);
        // one word for simulated: the long one takes the whole tile
        const std::string longer = tr(as_int(Text::simulated));
        const std::size_t at = note.find(longer);
        if (at != std::string::npos) {
            note.replace(at, longer.size(), tr(as_int(Text::tile_simulated)));
        }
        return std::make_pair(note, colors.warning);
    });
}

std::string Ui::why_words() const {
    if (model_.why == LinkWhy::None) {
        return {};
    }
    const std::size_t at = static_cast<std::size_t>(Text::why_no_server) + static_cast<std::size_t>(model_.why) - 1;
    std::string words = tr(as_int(static_cast<Text>(at)));
    return model_.why_detail.empty() ? words : words + "\n" + model_.why_detail;
}

bool Ui::server_page() {
    const Palette& colors = theme(model_.settings.theme);
    if (!model_.server_set) {
        // without an address it is the plain invitation to set one up; with one, what is still missing
        const bool more = model_.why != LinkWhy::None && model_.why != LinkWhy::NoServer;
        note(more ? why_words() : std::string(tr(as_int(Text::net_needed))), colors.warning);
        return false;
    }
    if (model_.audit_only) {
        note(tr(as_int(Text::audit_only)), colors.warning);
        return false;
    }
    if (!model_.detail.valid) {
        note(tr(as_int(Text::no_answer)), colors.warning);
        if (model_.why != LinkWhy::None) {
            note(why_words(), colors.text);
        }
        return false;
    }
    if (model_.detail.simulated) {
        note(tr(as_int(Text::simulated)), colors.warning);
    }
    return true;
}

void Ui::build_transmitter() {
    const Palette& colors = theme(model_.settings.theme);
    if (!server_page()) {
        return;
    }
    const Details& d = model_.detail;
    const auto said = [this, &colors](lv_obj_t* box, Text name, const std::string& value) {
        if (value.empty()) {
            line(box, tr(as_int(name)), tr(as_int(Text::not_reported)), colors.muted);
            return;
        }
        line(box, tr(as_int(name)), value, colors.text);
        as_data(lv_obj_get_child(lv_obj_get_child(box, -1), 1));
    };
    const int language = model_.settings.language;
    // where the unit is, at a glance: the name in the language of the screen, large, and the code of the server
    if (!d.unit_state.empty()) {
        const std::uint32_t tone = d.unit_state == "TX_ACTIVE"       ? colors.ok
                                   : d.unit_state == "FAULT_LATCHED" ? colors.danger
                                   : (d.unit_state == "ARM_PENDING" || d.unit_state == "ARMED_MUTED" ||
                                      d.unit_state == "RECOVERY_CHECK")
                                       ? colors.warning
                                       : colors.border;
        lv_obj_t* banner = card("", tone);
        lv_obj_set_style_border_width(banner, 3, 0);
        label(banner, tr(as_int(Text::unit_state)), 0, colors.muted);
        const std::string unit_name = state_name(d.unit_state, language);
        lv_obj_t* big = label(banner, unit_name.empty() ? d.unit_state : unit_name, 2,
                              tone == colors.border ? colors.text : tone);
        if (unit_name.empty()) {
            lv_obj_set_style_text_font(big, &synwave_font_latin_m, 0);
        }
        lv_label_set_long_mode(big, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(big, LV_PCT(100));
        as_data(label(banner, d.unit_state, 0, colors.muted));
    }
    lv_obj_t* box = card("", colors.border);
    // a word of the server in the language of the screen with its code beside it; an unknown one only as it came
    const auto coded = [this, &colors, &said, language](lv_obj_t* into, Text name, const std::string& code) {
        std::string word = server_word(code, language);
        if (word.empty()) {
            word = state_name(code, language);
        }
        if (word.empty()) {
            said(into, name, code);
            return;
        }
        line(into, tr(as_int(name)), word, colors.text);
        lv_obj_t* holder = lv_obj_get_child(into, -1);
        lv_obj_set_flex_flow(holder, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_t* value = lv_obj_get_child(holder, 1);
        lv_obj_set_flex_grow(value, 0);
        lv_obj_set_width(value, LV_SIZE_CONTENT);
        lv_obj_set_style_max_width(value, LV_PCT(52), 0);
        as_data(label(holder, code, 0, colors.muted));
    };
    coded(box, Text::tx_state, d.tx_state);
    if (d.unit_state.empty()) {
        said(box, Text::unit_state, d.unit_state);
    }
    if (!d.order_kind.empty()) {
        const auto worded = [language](const std::string& code) {
            const std::string word = server_word(code, language);
            return word.empty() ? code : word;
        };
        line(box, tr(as_int(Text::last_order)),
             worded(d.order_kind) + ": " + worded(d.order_status) + (d.order_detail.empty() ? "" : "\n" + d.order_detail), colors.text);
    }
    coded(box, Text::rf_condition, d.rf);
    coded(box, Text::tx_permission, d.transmit);
    std::string blockers;
    for (const std::string& blocker : d.blockers) {
        blockers += (blockers.empty() ? "" : "\n") + condition_text(blocker, model_.settings.language);
    }
    if (!blockers.empty()) {
        line(box, tr(as_int(Text::tx_blockers)), blockers, colors.text);
    }
    if (d.local_lock != LocalLock::Unsaid) {
        const Text word = d.local_lock == LocalLock::Set ? Text::lock_set
                          : d.local_lock == LocalLock::Off ? Text::lock_off
                                                           : Text::lock_unreadable;
        line(box, tr(as_int(Text::local_only)), tr(as_int(word)), d.local_lock == LocalLock::Off ? colors.text : colors.warning);
    }
    if (!d.holdover.empty()) {
        line(box, tr(as_int(Text::holdover_left)), "-", colors.warning);
        lv_obj_t* left = lv_obj_get_child(lv_obj_get_child(box, -1), 1);
        as_data(left);
        live(left, [this, &colors] { return std::pair<std::string, std::uint32_t>(model_.detail.holdover, colors.warning); });
        lv_obj_t* renew = button(box, tr(as_int(Text::holdover_renew)), [this] { ask(Question::RenewHoldover); }, colors.accent,
                                 colors.on_accent);
        lv_obj_set_width(renew, LV_PCT(100));
        if (!model_.can_renew) {
            lv_obj_add_state(renew, LV_STATE_DISABLED);
        }
        if (model_.renew_note != RenewNote::None) {
            const Text why = model_.renew_note == RenewNote::DabWaits   ? Text::holdover_dab
                             : model_.renew_note == RenewNote::NoPeriod ? Text::holdover_period
                                                                        : Text::holdover_refused;
            lv_obj_t* said = label(box, tr(as_int(why)), 0, colors.warning);
            lv_label_set_long_mode(said, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(said, LV_PCT(100));
        }
    }

    lv_obj_t* mute = card(tr(as_int(Text::mute_feedback)), colors.border);
    const std::pair<Text, Flag> readings[] = {
        {Text::fb_command, d.command_mute}, {Text::fb_permit, d.rf_permit}, {Text::fb_silent, d.rf_silent}};
    for (const auto& reading : readings) {
        const Text word = reading.second == Flag::Unread ? Text::unread
                                                         : (reading.second == Flag::Yes ? Text::yes : Text::word_no);
        line(mute, tr(as_int(reading.first)), tr(as_int(word)), reading.second == Flag::Unread ? colors.warning : colors.text);
    }
    if (!d.mute_status.empty()) {
        const bool confirmed = d.mute_status == "CONFIRMED";
        const Text word = confirmed ? Text::mute_confirmed
                                    : (d.mute_status == "REQUESTED" ? Text::mute_pending : Text::mute_unconfirmed);
        lv_obj_t* said_mute = label(mute, tr(as_int(word)), 0, confirmed ? colors.ok : colors.warning);
        lv_label_set_long_mode(said_mute, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(said_mute, LV_PCT(100));
    }

    lv_obj_t* stop = button(content_, tr(as_int(Text::stop_btn)), [this] { ask(Question::Stop); }, colors.accent, colors.on_accent);
    lv_obj_set_size(stop, LV_PCT(100), 70);
    if (!model_.can_stop) {
        lv_obj_add_state(stop, LV_STATE_DISABLED);
    }
    if (model_.stop_failed) {
        label(content_, tr(as_int(Text::mute_failed)), 0, colors.warning);
    }
    build_air();
    build_preflight();
}

// What became of the last order of a person.
void Ui::order_note() {
    if (model_.order == WritePhase::Idle) {
        return;
    }
    const Palette& colors = theme(model_.settings.theme);
    std::string said = tr(as_int(model_.order == WritePhase::Sending ? Text::cfg_sending
                                 : model_.order == WritePhase::Done  ? Text::order_sent
                                                                     : Text::cfg_refused));
    if (model_.order == WritePhase::Refused) {
        said += ": " + (model_.order_why.empty() ? std::string(tr(as_int(Text::no_answer))) : model_.order_why);
    }
    note(said, model_.order == WritePhase::Done      ? colors.ok
               : model_.order == WritePhase::Refused ? colors.danger
                                                     : colors.text);
}

// A button that acts only after a finger stayed on it for two seconds.
void Ui::hold_button(lv_obj_t* parent, const std::string& value, std::function<void()> action) {
    constexpr std::uint32_t kHoldMs = 2000;
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* object = button(parent, value, [] {}, colors.warning, 0x000000);
    lv_obj_set_size(object, LV_PCT(100), 80);
    auto since = std::make_shared<std::uint32_t>(0);
    auto fired = std::make_shared<bool>(false);
    bind(object, LV_EVENT_PRESSED, [this, since, fired](lv_obj_t*) {
        holding_ = true;
        *fired = false;
        *since = lv_tick_get();
    });
    bind(object, LV_EVENT_PRESSING, [since, fired, action = std::move(action)](lv_obj_t*) {
        if (!*fired && lv_tick_elaps(*since) >= kHoldMs) {
            *fired = true;
            action();
        }
    });
    for (const lv_event_code_t end : {LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST}) {
        bind(object, end, [this](lv_obj_t*) { holding_ = false; });
    }
}

// Arming and transmitting from the screen: only for a person signed in that the server allows. First the arming, after a
// question; then what the server says would go on air, and a button to be held.
void Ui::build_air() {
    const Palette& colors = theme(model_.settings.theme);
    if (!model_.air_on) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::arm_title)), colors.accent);
    const auto words = [this, box](Text what, std::uint32_t color) {
        lv_obj_t* said = label(box, tr(as_int(what)), 0, color);
        lv_label_set_long_mode(said, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(said, LV_PCT(100));
    };
    if (model_.user.empty()) {
        words(Text::sign_to_change, colors.muted);
        return;
    }
    if (!model_.may_air) {
        words(Text::cfg_no_permission, colors.warning);
        return;
    }
    const Details& d = model_.detail;
    const auto place = [this](const std::string& destination) {
        return std::string(tr(as_int(destination == "LOAD" ? Text::arm_load : Text::arm_antenna)));
    };
    if (d.arm.id.empty()) {
        lv_obj_t* choices = row(box);
        for (const char* destination : {"ANTENNA", "LOAD"}) {
            const std::string name = place(destination);
            lv_obj_t* arm = button(
                choices, std::string(tr(as_int(Text::arm_btn))) + ": " + name,
                [this, destination, name] {
                    pending_key_ = destination;
                    pending_literal_ = name;
                    ask(Question::Arm);
                },
                colors.accent, colors.on_accent);
            if (d.boot_id.empty() || d.generation < 0 || model_.order == WritePhase::Sending) {
                lv_obj_add_state(arm, LV_STATE_DISABLED);
            }
        }
    } else {
        words(Text::armed_check, colors.warning);
        line(box, tr(as_int(Text::arm_destination)), place(d.arm.destination), colors.text);
        std::string warnings;
        for (const std::string& warning : d.arm.warnings) {
            warnings += (warnings.empty() ? "" : "\n") + warning;
        }
        line(box, tr(as_int(Text::arm_warnings)), warnings.empty() ? std::string("-") : warnings,
             warnings.empty() ? colors.text : colors.warning);
        if (d.arm.simulated) {
            words(Text::simulated, colors.warning);
        }
        const std::string id = d.arm.id;
        const std::string digest = d.arm.digest;
        hold_button(box, tr(as_int(Text::hold_tx)), [this, id, digest] {
            if (actions_.order) {
                actions_.order({OrderKind::Activate, id, digest, -1});
            }
        });
    }
    order_note();
}

// The amplifier, the supplies, the temperatures and fans and the frequency: every reading of the server, by part.
void Ui::build_power() {
    const Palette& colors = theme(model_.settings.theme);
    const int language = model_.settings.language;
    lv_obj_t* tabs = row(content_);
    for (std::size_t i = 0; i < kPowerParts.size(); ++i) {
        const bool here = power_part_ == i;
        lv_obj_t* tab = button(tabs, group_name(kPowerParts[i].title, language), [this, i] { show_power(i); },
                               here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
        lv_obj_set_style_text_font(lv_obj_get_child(tab, 0), lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
    }
    if (!server_page()) {
        return;
    }
    button(content_, tr(as_int(Text::hi_title)), [this] { show_history(history_quantity_, history_span_); }, colors.surface,
           colors.text);
    lv_obj_t* values = row(content_);
    lv_obj_set_style_pad_column(values, 10, 0);
    lv_obj_set_flex_align(values, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    bool any = false;
    for (const Reading& r : model_.detail.readings) {
        if (in_part(r, kPowerParts[power_part_])) {
            any = true;
            reading_box(values, r);
        }
    }
    if (!any) {
        label(values, tr(as_int(Text::not_reported)), 0, colors.muted);
    }
    if (power_part_ == 0) {
        build_output_level();
    }
}

// The output level of the server and its timetable; they are changed on a page of their own (ui_edit.cpp).
void Ui::build_output_level() {
    const Palette& colors = theme(model_.settings.theme);
    const PowerView& p = model_.power;
    if (!p.valid) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::pw_title)), colors.border);
    const auto said = [this, box](Text name, const std::string& value, std::uint32_t color) {
        line(box, tr(as_int(name)), value, color);
        // words of the screen need the letters of its language, figures look the same in it
        lv_obj_set_style_text_font(lv_obj_get_child(lv_obj_get_child(box, -1), 1), lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
    };
    if (p.simulated && !model_.detail.simulated) {
        label(box, tr(as_int(Text::simulated)), 0, colors.warning);
    }
    said(Text::pw_level, p.level, colors.text);
    if (!p.configured.empty()) {
        said(Text::pw_configured, p.configured, colors.text);
    }
    if (p.ramping && !p.target.empty()) {
        said(Text::pw_target, p.target, colors.warning);
    }
    if (!p.ceiling.empty()) {
        said(Text::pw_ceiling, p.ceiling, colors.text);
    }
    if (p.reason != Text::count) {
        said(Text::pw_why, tr(as_int(p.reason)), p.reason == Text::pw_held_clock ? colors.warning : colors.text);
    }
    said(Text::pw_timetable, tr(as_int(p.timetable_on ? Text::yes : Text::word_no)), colors.text);
    if (!p.clock.empty()) {
        said(Text::nt_clock, p.clock, colors.warning);
    }
    lv_obj_t* change = button(box, tr(as_int(Text::ed_level_edit)), [this] { show(Page::Level); }, colors.accent, colors.on_accent);
    lv_obj_set_style_min_height(change, 52, 0);
}

// The parts of a page and, when there is more than one, the channels.
void Ui::wave_tabs(const std::vector<Text>& names, std::size_t shown, std::function<void(std::size_t)> open) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* tabs = row(content_);
    for (std::size_t i = 0; i < names.size(); ++i) {
        const bool here = shown == i;
        button(tabs, tr(as_int(names[i])), [open, i] { open(i); }, here ? colors.accent : colors.surface,
               here ? colors.on_accent : colors.text);
    }
}

std::size_t Ui::channel_tabs(const std::vector<int>& numbers) {
    const Palette& colors = theme(model_.settings.theme);
    if (channel_ >= numbers.size()) {
        channel_ = 0;
    }
    if (numbers.size() > 1) {
        lv_obj_t* tabs = row(content_);
        for (std::size_t i = 0; i < numbers.size(); ++i) {
            const bool here = channel_ == i;
            button(tabs, std::to_string(numbers[i]),
                   [this, i] {
                       channel_ = i;
                       build_page();
                   },
                   here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
        }
    }
    return channel_;
}

// Which channel is shown, whether its snapshot is good and whether it is simulated.
void Ui::wave_head(bool fm, std::size_t at) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* head = label(content_, "", 0, colors.warning);
    live(head, [this, fm, at, &colors] {
        const int language = model_.settings.language;
        const std::size_t count = fm ? model_.detail.fm.size() : model_.detail.dab.size();
        if (at >= count) {
            return std::make_pair(std::string(tr(as_int(Text::not_reported))), colors.warning);
        }
        const int number = fm ? model_.detail.fm[at].number : model_.detail.dab[at].number;
        Reading snapshot;
        snapshot.quality = fm ? model_.detail.fm[at].quality : model_.detail.dab[at].quality;
        snapshot.hardware = fm ? model_.detail.fm[at].hardware : model_.detail.dab[at].hardware;
        const std::string note = reading_note(snapshot, language);
        return std::make_pair(std::string(tr(as_int(Text::w_channel))) + " " + std::to_string(number) +
                                  (note.empty() ? "" : "  -  " + note),
                              note.empty() ? colors.muted : colors.warning);
    });
}

void Ui::wave_cards(bool fm, std::size_t at, std::size_t tab) {
    const Palette& colors = theme(model_.settings.theme);
    // the cards of the model as it is now, or none
    const auto cards = [this, fm, at, tab]() -> const std::vector<WaveCard>* {
        if (fm) {
            if (at >= model_.detail.fm.size()) {
                return nullptr;
            }
            const FmChannel& c = model_.detail.fm[at];
            return &(tab == 0 ? c.signal : (tab == 1 ? c.audio : c.rds));
        }
        if (at >= model_.detail.dab.size()) {
            return nullptr;
        }
        const DabChannel& c = model_.detail.dab[at];
        return &(tab == 0 ? c.multiplex : (tab == 1 ? c.services : c.outputs));
    };
    const std::vector<WaveCard>* now = cards();
    if (now == nullptr || now->empty()) {
        note(tr(as_int(Text::not_reported)), colors.muted);
        return;
    }
    for (std::size_t i = 0; i < now->size(); ++i) {
        const WaveCard& shown = (*now)[i];
        std::string title = tr(as_int(shown.title));
        if (!shown.of.empty()) {
            title += "  " + shown.of;
        }
        lv_obj_t* box = card(title, colors.border);
        if (shown.meters) {
            for (const bool right : {false, true}) {
                auto levels = std::make_shared<StreamStation>();
                meter(
                    box,
                    [cards, i, levels]() -> const StreamStation* {
                        const std::vector<WaveCard>* list = cards();
                        const WaveCard empty{};
                        const WaveCard& c = list != nullptr && i < list->size() ? (*list)[i] : empty;
                        levels->peak_left = c.peak[0] ? c.peak[0] : c.level[0];
                        levels->peak_right = c.peak[1] ? c.peak[1] : c.level[1];
                        levels->rms_left = c.level[0];
                        levels->rms_right = c.level[1];
                        return levels.get();
                    },
                    right, live_, 560, [cards, i]() {
                        const std::vector<WaveCard>* list = cards();
                        return list != nullptr && i < list->size() ? (*list)[i].live_id : std::string();
                    });
            }
        }
        for (std::size_t j = 0; j < shown.lines.size(); ++j) {
            line(box, tr(as_int(shown.lines[j].name)), "-", colors.text);
            lv_obj_t* value = lv_obj_get_child(lv_obj_get_child(box, -1), 1);
            live(value, [this, cards, i, j, &colors] {
                const std::vector<WaveCard>* list = cards();
                if (list == nullptr || i >= list->size() || j >= (*list)[i].lines.size()) {
                    return std::make_pair(std::string("-"), colors.muted);
                }
                const WaveLine& said = (*list)[i].lines[j];
                const std::string words = said.word ? std::string(tr(as_int(said.yes ? Text::yes : Text::word_no)))
                                                    : said.value;
                return std::make_pair(words, said.warn ? colors.warning : colors.text);
            });
        }
    }
}

// The multiplex signal as bars, from -80 to 0 dB.
void Ui::spectrum(std::size_t at) {
    const Palette& colors = theme(model_.settings.theme);
    if (at >= model_.detail.fm.size() || model_.detail.fm[at].spectrum.empty()) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::w_spectrum)), colors.border);
    lv_obj_t* chart = lv_chart_create(box);
    lv_obj_set_size(chart, LV_PCT(100), 160);
    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    filled(chart);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, -80, 0);
    lv_chart_set_point_count(chart, static_cast<std::uint32_t>(model_.detail.fm[at].spectrum.size()));
    lv_chart_set_div_line_count(chart, 5, 7);
    lv_obj_set_style_bg_color(chart, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_color(chart, lv_color_hex(colors.border), 0);
    lv_obj_set_style_line_color(chart, lv_color_hex(colors.border), LV_PART_MAIN);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    lv_chart_series_t* series = lv_chart_add_series(chart, lv_color_hex(colors.accent), LV_CHART_AXIS_PRIMARY_Y);
    live_.push_back([this, at, chart, series] {
        if (at >= model_.detail.fm.size()) {
            return;
        }
        const std::vector<float>& levels = model_.detail.fm[at].spectrum;
        const std::uint32_t points = lv_chart_get_point_count(chart);
        for (std::uint32_t i = 0; i < points; ++i) {
            const int level = i < levels.size() ? static_cast<int>(levels[i]) : LV_CHART_POINT_NONE;
            lv_chart_set_value_by_id(chart, series, i, level);
        }
        lv_chart_refresh(chart);
    });
    live_.back()();
}

// The frequency in large figures and the peak deviation on a scale with the 75 kHz limit of FM broadcasting.
void Ui::fm_hero(std::size_t at) {
    const Palette& colors = theme(model_.settings.theme);
    if (at >= model_.detail.fm.size()) {
        return;
    }
    lv_obj_t* box = card("", colors.accent);
    const auto value_of = [this, at](Text name) {
        if (at < model_.detail.fm.size() && !model_.detail.fm[at].signal.empty()) {
            for (const WaveLine& line : model_.detail.fm[at].signal.front().lines) {
                if (line.name == name) {
                    return line.value;
                }
            }
        }
        return std::string("-");
    };
    lv_obj_t* frequency = label(box, "-", 2, colors.text);
    lv_obj_set_style_text_font(frequency, &synwave_font_latin_l, 0);
    live(frequency, [value_of, &colors] { return std::make_pair(value_of(Text::w_frequency), colors.text); });
    lv_obj_t* head = row(box);
    label(head, tr(as_int(Text::w_deviation)), 0, colors.muted);
    lv_obj_t* said = label(head, "-", 0, colors.text);
    as_data(said);
    live(said, [value_of, &colors] { return std::make_pair(value_of(Text::w_deviation), colors.text); });
    constexpr int kScale = 100000;  // Hz at the right end of the bar
    lv_obj_t* bar = lv_bar_create(box);
    lv_obj_set_size(bar, LV_PCT(100), 22);
    lv_bar_set_range(bar, 0, kScale);
    lv_obj_set_style_anim_duration(bar, 250, 0);  // the bar glides between the readings instead of jumping
    lv_obj_set_style_radius(bar, 6, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 6, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, lv_color_hex(colors.background), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    live_.push_back([bar, value_of, &colors] {
        const std::string words = value_of(Text::w_deviation);
        const long hz = std::strtol(words.c_str(), nullptr, 10);  // "68210 Hz"; a dash reads as nothing
        lv_bar_set_value(bar, static_cast<std::int32_t>(std::clamp(hz, 0L, static_cast<long>(kScale))), LV_ANIM_ON);
        lv_obj_set_style_bg_color(bar, lv_color_hex(hz > 75000 ? colors.danger : colors.ok), LV_PART_INDICATOR);
    });
    live_.back()();
    label(box, tr(as_int(Text::w_peak_scale)), 0, colors.muted);
}

void Ui::build_fm() {
    std::vector<Text> tabs{Text::tab_signal, Text::audio_in, Text::nav_rds};
    if (model_.settings.analyzer_screens) {
        tabs.push_back(Text::an_tab);
    } else if (fm_tab_ == 3) {
        fm_tab_ = 0;
    }
    wave_tabs(tabs, fm_tab_, [this](std::size_t tab) { show_fm(tab); });
    if (!server_page()) {
        return;
    }
    if (fm_tab_ == 3) {
        build_rf(false);
        return;
    }
    std::vector<int> numbers;
    for (const FmChannel& c : model_.detail.fm) {
        numbers.push_back(c.number);
    }
    const std::size_t at = channel_tabs(numbers);
    wave_head(true, at);
    if (fm_tab_ == 0) {
        fm_hero(at);
    }
    wave_cards(true, at, fm_tab_);
    if (fm_tab_ == 0) {
        spectrum(at);
    }
}

void Ui::build_dab() {
    std::vector<Text> tabs{Text::tab_multiplex, Text::services, Text::tab_outputs};
    if (model_.settings.analyzer_screens) {
        tabs.push_back(Text::an_tab);
    } else if (dab_tab_ == 3) {
        dab_tab_ = 0;
    }
    wave_tabs(tabs, dab_tab_, [this](std::size_t tab) { show_dab(tab); });
    if (!server_page()) {
        return;
    }
    if (dab_tab_ == 3) {
        build_rf(true);
        return;
    }
    std::vector<int> numbers;
    for (const DabChannel& c : model_.detail.dab) {
        numbers.push_back(c.number);
    }
    const std::size_t at = channel_tabs(numbers);
    wave_head(false, at);
    wave_cards(false, at, dab_tab_);
    if (dab_tab_ == 2) {
        build_chain_network();
        build_reception();
    }
}

void Ui::show_config(std::size_t group) {
    config_group_ = group;
    show(Page::Config);
}

// Every FM and DAB output at once. A switch writes the setting of that output through the same code and confirmation as
// the settings page; nothing here arms or transmits.
void Ui::build_programs() {
    const Palette& colors = theme(model_.settings.theme);
    if (model_.programs.units.empty()) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::sv_title)), colors.border);
    for (const ProgramState& program : model_.programs.units) {
        std::string words = tr(as_int(!program.known ? Text::not_reported : (program.running ? Text::sv_running : Text::sv_stopped)));
        if (program.running && program.memory_mb >= 0) {
            words += "  " + std::to_string(static_cast<int>(program.memory_mb + 0.5)) + " MB";
        }
        if (program.running && program.cpu_percent >= 0) {
            words += "  CPU " + std::to_string(static_cast<int>(program.cpu_percent + 0.5)) + " %";
        }
        line(box, program.unit, words, program.running ? colors.ok : colors.muted);
        data_text(lv_obj_get_child(lv_obj_get_child(box, -1), 0));
    }
}

void Ui::build_outputs() {
    const Palette& colors = theme(model_.settings.theme);
    if (!server_page()) {
        return;
    }
    const std::vector<OutputItem>& items = model_.detail.outputs;
    if (items.empty()) {
        note(tr(as_int(Text::not_reported)), colors.muted);
        return;
    }
    // a change needs the permission, the code of the technician and, for these settings, the RF off
    const SettingsView& equipment = model_.detail.equipment;
    const bool may = model_.may_configure && equipment.valid && editing(model_.settings, Editing::Equipment) &&
                     model_.write != WritePhase::Sending;
    if (!model_.may_configure) {
        note(tr(as_int(Text::cfg_no_permission)), colors.warning);
    } else if (equipment.valid && !equipment.rf_off) {
        note(tr(as_int(Text::cfg_rf_off_only)), colors.warning);
    }
    for (const OutputItem& item : items) {
        const std::string title = std::string(item.fm ? "FM " : "DAB ") + std::to_string(item.channel) + "  -  " +
                                  tr(as_int(item.enabled ? Text::ed_on : Text::ed_off));
        lv_obj_t* box = card(title, item.enabled ? colors.accent : colors.border);
        line(box, tr(as_int(Text::w_frequency)), item.frequency, colors.text);
        line(box, tr(as_int(Text::w_label)), item.name, colors.text);
        if (item.fm) {
            line(box, tr(as_int(Text::w_deviation)), item.deviation, colors.text);
        } else {
            line(box, tr(as_int(Text::w_block)), item.block, colors.text);
            line(box, tr(as_int(Text::services)), item.services, colors.text);
            line(box, tr(as_int(Text::w_capacity)), item.capacity, colors.text);
            line(box, tr(as_int(Text::out_chain)), item.chain.empty() ? "-" : item.chain, colors.text);
        }
        const std::string key = std::string(item.fm ? "fm." : "dab.") + std::to_string(item.channel) + ".enabled";
        const bool wanted = !item.enabled;
        lv_obj_t* change = button(box, tr(as_int(wanted ? Text::out_switch_on : Text::out_switch_off)),
                                  [this, key, wanted] {
                                      pending_key_ = key;
                                      pending_literal_ = wanted ? "true" : "false";
                                      pending_apply_ = Apply::RfOff;
                                      protect(Question::Write);
                                  },
                                  colors.accent, colors.on_accent);
        if (!may || !equipment.rf_off) {
            lv_obj_add_state(change, LV_STATE_DISABLED);
        }
    }
}

std::vector<Field> Ui::config_fields() const {
    const int language = model_.settings.language;
    if (config_group_ >= kSettingGroups.size()) {
        return limit_fields(config_quantity_, language);
    }
    return fields_of(kSettingGroups[config_group_].id, config_channel_, language);
}

// The settings of the equipment: those of SYNWAVE-STUDIO, by group and channel, and the limits of the alarms.
void Ui::build_config() {
    const Palette& colors = theme(model_.settings.theme);
    const int language = model_.settings.language;
    const bool limits = config_group_ >= kSettingGroups.size();
    lv_obj_t* tabs = row(content_);
    for (std::size_t i = 0; i <= kSettingGroups.size(); ++i) {
        const bool here = config_group_ == i;
        const std::string title = i < kSettingGroups.size() ? std::string(kSettingGroups[i].name[language_index(language)])
                                                            : std::string(tr(as_int(Text::lim_title)));
        lv_obj_t* tab = button(tabs, title, [this, i] { show_config(i); }, here ? colors.accent : colors.surface,
                               here ? colors.on_accent : colors.text);
        lv_obj_set_style_text_font(lv_obj_get_child(tab, 0), lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
    }
    if (!server_page()) {
        return;
    }
    const SettingsView& equipment = model_.detail.equipment;
    if (!equipment.valid) {
        note(tr(as_int(Text::not_reported)), colors.muted);
        return;
    }
    if (model_.write != WritePhase::Idle) {
        std::string said = tr(as_int(model_.write == WritePhase::Sending ? Text::cfg_sending
                                     : model_.write == WritePhase::Done  ? Text::cfg_applied
                                                                         : Text::cfg_refused));
        if (model_.write == WritePhase::Refused) {
            said += ": " + write_words(model_.level ? model_.level->limit : std::nullopt);
        }
        note(said, model_.write == WritePhase::Done      ? colors.ok
                   : model_.write == WritePhase::Refused ? colors.danger
                                                         : colors.text);
    }
    if (model_.pin_mode && model_.user.empty()) {
        note(tr(as_int(Text::sign_to_change)), colors.warning);
    } else if (!model_.code_set && model_.user.empty()) {
        code_line(content_);  // says that a code is needed and offers to set it
    }
    // a person signed in, or, where the server has no PIN sign in, the technician code
    const bool may_order = !model_.user.empty() || (!model_.pin_mode && model_.code_set);
    if (limits) {
        std::string options;
        for (const LimitSpec& spec : kLimits) {
            options += (options.empty() ? "" : "\n") + quantity_name(spec.id, language);
        }
        lv_obj_t* pick = lv_dropdown_create(content_);
        lv_dropdown_set_options(pick, options.c_str());
        lv_dropdown_set_selected(pick, static_cast<std::uint32_t>(config_quantity_));
        lv_dropdown_set_symbol(pick, nullptr);
        lv_obj_set_width(pick, LV_PCT(100));
        const lv_font_t* font = lv_obj_get_style_text_font(link_label_, LV_PART_MAIN);
        lv_obj_set_style_text_font(pick, font, 0);
        lv_obj_set_style_text_font(lv_dropdown_get_list(pick), font, 0);
        for (lv_obj_t* part : {pick, lv_dropdown_get_list(pick)}) {
            lv_obj_set_style_bg_color(part, lv_color_hex(colors.background), 0);
            lv_obj_set_style_text_color(part, lv_color_hex(colors.text), 0);
            lv_obj_set_style_border_color(part, lv_color_hex(colors.border), 0);
        }
        bind(pick, LV_EVENT_VALUE_CHANGED, [this](lv_obj_t* object) {
            config_quantity_ = lv_dropdown_get_selected(object);
            build_page();
        });
    } else if (channelled(kSettingGroups[config_group_].id)) {
        lv_obj_t* channels = row(content_);
        label(channels, tr(as_int(Text::w_channel)), 0, colors.muted);
        for (int channel = 1; channel <= 8; ++channel) {
            const bool here = config_channel_ == channel;
            button(channels, std::to_string(channel),
                   [this, channel] {
                       config_channel_ = channel;
                       build_page();
                   },
                   here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
        }
    }

    lv_obj_t* box = card("", colors.border);
    const std::vector<Field> fields = config_fields();
    for (std::size_t i = 0; i < fields.size(); ++i) {
        const Field& field = fields[i];
        const bool permitted = field.programme ? model_.may_programme : model_.may_configure;
        const bool blocked = field.apply == Apply::RfOff && !equipment.rf_off;
        const bool switched_off = !editing(model_.settings, editing_of(field.key));
        lv_obj_t* holder = row(box);
        lv_obj_set_flex_flow(holder, LV_FLEX_FLOW_ROW);
        lv_obj_t* name = label(holder, field.name, 0, colors.muted);
        lv_label_set_long_mode(name, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(name, LV_PCT(40));
        lv_obj_t* value = label(holder, "-", 0, colors.text);
        lv_label_set_long_mode(value, LV_LABEL_LONG_WRAP);
        lv_obj_set_flex_grow(value, 1);
        live(value, [this, field, &colors] {
            return std::make_pair(shown_setting(field, model_.detail.equipment, model_.settings.language), colors.text);
        });
        lv_obj_t* change = button(holder, tr(as_int(Text::cfg_edit)), [this, i] { edit_setting(i); }, colors.accent,
                                  colors.on_accent);
        lv_obj_set_style_pad_ver(change, 8, 0);
        lv_obj_set_style_text_font(lv_obj_get_child(change, 0), lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
        if (!permitted || blocked || switched_off || !may_order || model_.write == WritePhase::Sending) {
            lv_obj_add_state(change, LV_STATE_DISABLED);
        }
        if (field.key == "system.history_days" && equipment.history_space.valid) {
            lv_obj_t* room = label(box, "", 0, colors.muted);
            lv_label_set_long_mode(room, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(room, LV_PCT(100));
            live(room, [this, &colors] {
                return std::make_pair(history_space_line(model_.detail.equipment.history_space, model_.settings.language),
                                      colors.muted);
            });
        }
        if (!permitted || blocked || switched_off) {
            lv_obj_t* why = label(box, tr(as_int(switched_off ? Text::ed_off_here : !permitted ? Text::cfg_no_permission : Text::cfg_rf_off_only)), 0, colors.warning);
            lv_label_set_long_mode(why, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(why, LV_PCT(100));
        }
    }

    if (equipment.can_rollback) {
        lv_obj_t* back = button(content_, tr(as_int(Text::cfg_rollback)),
                                [this] {
                                    pending_key_.clear();
                                    pending_literal_.clear();
                                    pending_apply_ = Apply::Live;
                                    protect(Question::Write);
                                },
                                colors.surface, colors.text);
        if (!(model_.may_programme || model_.may_configure) || !may_order || !editing(model_.settings, Editing::Equipment)) {
            lv_obj_add_state(back, LV_STATE_DISABLED);
        }
    }
}

void Ui::submit_setting(const Field& field, const std::string& typed) {
    const std::optional<std::string> literal = literal_of(field, typed);
    if (!literal) {
        if (edit_note_ != nullptr) {
            lv_label_set_text(edit_note_, tr(as_int(Text::bad_value)));
        }
        return;
    }
    pending_key_ = field.key;
    pending_literal_ = *literal;
    pending_apply_ = field.apply;
    protect(Question::Write);
}

// The window of one setting: what is allowed, and the way to type or choose it. Nothing is sent from here: the technician
// code and a confirmation come first.
void Ui::edit_setting(std::size_t index) {
    const std::vector<Field> fields = config_fields();
    if (index >= fields.size()) {
        return;
    }
    const Field field = fields[index];
    const Palette& colors = theme(model_.settings.theme);
    close_dialog();
    dialog_ = lv_obj_create(lv_screen_active());
    lv_obj_set_size(dialog_, 1024, 600);
    lv_obj_set_pos(dialog_, 0, 0);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_style_pad_all(dialog_, 16, 0);
    lv_obj_remove_flag(dialog_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* title = label(dialog_, field.name, 1, colors.text);
    lv_label_set_long_mode(title, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(title, 720);
    lv_obj_set_pos(title, 20, 10);
    const std::string range = range_of(field);
    if (!range.empty()) {
        lv_obj_set_pos(label(dialog_, range, 0, colors.muted), 20, 80);
    }
    edit_note_ = label(dialog_, "", 0, colors.danger);
    lv_obj_set_pos(edit_note_, 20, 180);
    lv_obj_t* cancel = button(dialog_, tr(as_int(Text::cancel)), [this] { close_dialog(); }, colors.border, 0xFFFFFF);
    lv_obj_set_pos(cancel, 780, 10);
    edit_field_ = nullptr;

    if (field.type == SettingType::Boolean) {
        lv_obj_t* yes = button(dialog_, tr(as_int(Text::yes)), [this, field] { submit_setting(field, "true"); },
                               colors.accent, colors.on_accent);
        lv_obj_set_pos(yes, 20, 240);
        lv_obj_set_size(yes, 300, 90);
        lv_obj_t* no = button(dialog_, tr(as_int(Text::word_no)), [this, field] { submit_setting(field, "false"); },
                              colors.accent, colors.on_accent);
        lv_obj_set_pos(no, 360, 240);
        lv_obj_set_size(no, 300, 90);
        return;
    }
    if (field.type == SettingType::Enum) {
        std::string options;
        std::uint32_t selected = 0;
        const std::string current = editable(field, model_.detail.equipment);
        const std::vector<std::string> values = options_of(field);
        for (std::size_t i = 0; i < values.size(); ++i) {
            options += (i == 0 ? "" : "\n") + values[i];
            if (values[i] == current) {
                selected = static_cast<std::uint32_t>(i);
            }
        }
        lv_obj_t* roller = lv_roller_create(dialog_);
        lv_roller_set_options(roller, options.c_str(), LV_ROLLER_MODE_NORMAL);
        lv_obj_set_style_text_font(roller, &synwave_font_latin_m, 0);
        lv_roller_set_visible_row_count(roller, 5);
        lv_roller_set_selected(roller, selected, LV_ANIM_OFF);
        lv_obj_set_width(roller, 360);
        lv_obj_set_pos(roller, 20, 220);
        lv_obj_t* save = button(dialog_, tr(as_int(Text::save)),
                                [this, field, values, roller] {
                                    const std::size_t at = lv_roller_get_selected(roller);
                                    if (at < values.size()) {
                                        submit_setting(field, values[at]);
                                    }
                                },
                                colors.accent, colors.on_accent);
        lv_obj_set_pos(save, 420, 300);
        return;
    }
    edit_field_ = lv_textarea_create(dialog_);
    lv_textarea_set_one_line(edit_field_, true);
    lv_textarea_set_text(edit_field_, editable(field, model_.detail.equipment).c_str());
    lv_obj_set_style_text_font(edit_field_, &synwave_font_latin_m, 0);
    lv_obj_set_size(edit_field_, 720, 56);
    lv_obj_set_pos(edit_field_, 20, 115);
    lv_obj_t* save = button(dialog_, tr(as_int(Text::save)),
                            [this, field] { submit_setting(field, lv_textarea_get_text(edit_field_)); }, colors.accent,
                            colors.on_accent);
    lv_obj_set_pos(save, 780, 115);
    lv_obj_t* keys = lv_keyboard_create(dialog_);
    lv_obj_set_style_text_font(keys, &lv_font_montserrat_24, 0);
    lv_keyboard_set_mode(keys, field.type == SettingType::Text ? LV_KEYBOARD_MODE_TEXT_LOWER : LV_KEYBOARD_MODE_NUMBER);
    lv_obj_set_size(keys, 980, 300);
    lv_obj_align(keys, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(keys, edit_field_);
    bind(keys, LV_EVENT_READY, [this, field](lv_obj_t*) { submit_setting(field, lv_textarea_get_text(edit_field_)); });
    bind(keys, LV_EVENT_CANCEL, [this](lv_obj_t*) { close_dialog(); });
}

void Ui::build_alarms() {
    const Palette& colors = theme(model_.settings.theme);
    // without a server, the alarms the compute module sends over the USB link
    if (!model_.server_set && model_.list_usb && model_.linked) {
        list_rows(ListKind::Alarms);
        return;
    }
    if (!server_page()) {
        return;
    }
    const Details& d = model_.detail;
    build_ews();
    order_note();
    if (d.alarms.empty()) {
        note(tr(as_int(Text::al_none)), colors.ok);
        build_notices();
        return;
    }
    note(std::string(tr(as_int(Text::al_history))) + "  (" + std::to_string(d.active_alarms) + " / " +
             std::to_string(d.total_alarms) + ")",
         colors.muted);
    for (const AlarmRow& a : d.alarms) {
        lv_obj_t* box = card("", a.active ? severity_color(colors, a.severity) : colors.border);
        const std::string severity = server_word(a.severity, model_.settings.language);
        lv_obj_t* head = row(box);
        as_data(label(head, a.code, 0, colors.text));
        label(head, severity.empty() ? a.severity : severity, 0,
              severity_color(colors, a.severity) == colors.border ? colors.muted : severity_color(colors, a.severity));
        as_data(label(head, a.source, 0, colors.muted));
        std::string state = tr(as_int(a.active ? Text::al_active : Text::al_closed));
        if (a.latched) {
            state += std::string("  -  ") + tr(as_int(Text::al_latched));
        }
        label(box, state, 0, a.active ? severity_color(colors, a.severity) : colors.muted);
        as_data(label(box, a.started + "  >  " + a.updated, 0, colors.muted));
        if (!a.acknowledged_by.empty()) {
            label(box, std::string(tr(as_int(Text::al_ack))) + ": " + a.acknowledged_by, 0, colors.muted);
        }
        // only a person signed in: to acknowledge, one press; to clear a latched fault, a question that names it
        const bool to_ack = model_.may_ack && a.active && a.acknowledged_by.empty();
        const bool to_clear = model_.may_clear && a.active && a.latched;
        if (model_.user.empty() || a.id.empty() || (!to_ack && !to_clear)) {
            continue;
        }
        lv_obj_t* orders = row(box);
        if (to_ack) {
            button(orders, tr(as_int(Text::ack_btn)),
                   [this, id = a.id] {
                       if (actions_.order) {
                           actions_.order({OrderKind::Acknowledge, id, {}, -1});
                       }
                   },
                   colors.accent, colors.on_accent);
        }
        if (to_clear) {
            button(orders, tr(as_int(Text::clear_btn)),
                   [this, id = a.id, cause = a.code + "  " + a.source] {
                       pending_key_ = id;
                       pending_literal_ = cause;
                       ask(Question::ClearFault);
                   },
                   colors.warning, 0x000000);
        }
    }
    build_notices();
}

// Programme and RDS: only what the server said and is worth a look.
void Ui::build_notices() {
    const Palette& colors = theme(model_.settings.theme);
    const Notices& n = model_.notices;
    const bool programme = n.programme && (!n.override_by.empty() || !n.next_change.empty() || !n.skipped.empty());
    const bool rds = n.rds && (!n.traffic.empty() || !n.altered.empty() || !n.encoder_connected || !n.preset.empty() ||
                               !n.scheduled.empty() || !n.sourced.empty() || !n.unsupported.empty() || !n.clock.empty());
    // the streaming stations of which something is to be noticed
    bool streams = !model_.streams.alarms.empty();
    for (const StreamStation& station : model_.streams.stations) {
        streams = streams || !station.alarms.empty();
    }
    if (!programme && !rds && !streams) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::nt_title)), colors.border);
    const auto said = [this, box, &colors](Text name, const std::string& value, std::uint32_t color) {
        line(box, tr(as_int(name)), value, color);
        as_data(lv_obj_get_child(lv_obj_get_child(box, -1), 1));
    };
    if (!n.override_by.empty()) {
        said(Text::nt_override, n.override_by + (n.override_until.empty() ? "" : "  >  " + n.override_until), colors.warning);
    }
    if (!n.next_change.empty()) {
        said(Text::nt_next, n.next_change, colors.text);
    }
    for (const std::string& skipped : n.skipped) {
        said(Text::nt_skipped, skipped, colors.warning);
    }
    for (const std::string& traffic : n.traffic) {
        said(Text::nt_traffic, traffic, colors.warning);
    }
    for (const std::string& altered : n.altered) {
        said(Text::nt_altered, altered, colors.warning);
    }
    if (!n.preset.empty()) {
        const std::string why = n.preset_reason == Text::count ? std::string() : std::string(tr(as_int(n.preset_reason)));
        said(Text::nt_preset, n.preset + (why.empty() ? "" : "  -  " + why), colors.text);
        // the reason is a word of the screen: it needs the letters of its language
        lv_obj_set_style_text_font(lv_obj_get_child(lv_obj_get_child(box, -1), 1), lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
    }
    const auto fields = [this](const std::vector<std::string>& names) {
        std::string joined;
        for (const std::string& name : names) {
            const std::string word = name == "ps" ? std::string("PS") : name == "radiotext" ? std::string("RT") : name;
            joined += (joined.empty() ? "" : ", ") + word;
        }
        return joined;
    };
    if (!n.scheduled.empty()) {
        said(Text::nt_scheduled, fields(n.scheduled), colors.text);
    }
    if (!n.sourced.empty()) {
        said(Text::nt_sourced, fields(n.sourced), colors.text);
    }
    for (const std::string& missing : n.unsupported) {
        said(Text::nt_unsupported, missing, colors.warning);
    }
    if (!n.clock.empty()) {
        said(Text::nt_clock, n.clock, colors.warning);
    }
    for (const StationAlarm& alarm : model_.streams.alarms) {
        said(Text::tab_streaming, station_alarm_words(alarm), alarm.critical ? colors.danger : colors.warning);
        lv_obj_set_style_text_font(lv_obj_get_child(lv_obj_get_child(box, -1), 1), lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
    }
    for (const StreamStation& station : model_.streams.stations) {
        for (const StationAlarm& alarm : station.alarms) {
            line(box, station.name, station_alarm_words(alarm), alarm.critical ? colors.danger : colors.warning);
            as_data(lv_obj_get_child(lv_obj_get_child(box, -1), 0));
        }
    }
    if (n.rds && !n.encoder_connected) {
        lv_obj_t* none = label(box, tr(as_int(Text::nt_no_encoder)), 0, colors.muted);
        lv_label_set_long_mode(none, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(none, LV_PCT(100));
    }
}

// What the RF analyzer measured, as the server passes it on; without it, why there is nothing.
void Ui::build_analyzer(bool dab) {
    const Palette& colors = theme(model_.settings.theme);
    const AnalyzerView& a = model_.analyzer;
    if (!a.loaded || a.dab != dab) {
        note(tr(as_int(Text::an_no_answer)), colors.muted);
        return;
    }
    if (!a.enabled) {
        note(tr(as_int(Text::an_none)), colors.muted);
        return;
    }
    if (!a.has_reading) {
        note(std::string(tr(as_int(Text::an_no_answer))) + "  (" + a.link + ")", colors.warning);
        return;
    }
    if (a.simulated && !model_.detail.simulated) {  // the page already says so
        note(tr(as_int(Text::simulated)), colors.warning);
    }
    if (a.stale) {
        note(tr(as_int(Text::q_stale)), colors.warning);
    }
    if (!a.status.empty() && a.status != "ok") {
        note(std::string(tr(as_int(Text::not_reported))) + "  (" + a.status + ")", colors.warning);
    }
    for (std::size_t i = 0; i < a.cards.size(); ++i) {
        lv_obj_t* box = card(tr(as_int(a.cards[i].title)), colors.border);
        for (std::size_t j = 0; j < a.cards[i].lines.size(); ++j) {
            line(box, tr(as_int(a.cards[i].lines[j].name)), "-", colors.text);
            lv_obj_t* value = lv_obj_get_child(lv_obj_get_child(box, -1), 1);
            live(value, [this, i, j, &colors] {
                const std::vector<WaveCard>& cards = model_.analyzer.cards;
                if (i >= cards.size() || j >= cards[i].lines.size()) {
                    return std::make_pair(std::string("-"), colors.muted);
                }
                const WaveLine& said = cards[i].lines[j];
                const std::string words = said.word ? std::string(tr(as_int(said.yes ? Text::yes : Text::word_no))) : said.value;
                return std::make_pair(words, said.warn ? colors.warning : colors.text);
            });
        }
    }
    if (a.spectrum.empty()) {
        waterfall();
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::w_spectrum)), colors.border);
    if (a.simulated) {
        label(box, tr(as_int(Text::tile_simulated)), 0, colors.warning);
    }
    lv_obj_t* chart = lv_chart_create(box);
    lv_obj_set_size(chart, LV_PCT(100), 180);
    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    filled(chart);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, -120, 0);
    lv_chart_set_point_count(chart, static_cast<std::uint32_t>(a.spectrum.size()));
    lv_chart_set_div_line_count(chart, 5, 7);
    lv_obj_set_style_bg_color(chart, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_color(chart, lv_color_hex(colors.border), 0);
    lv_obj_set_style_line_color(chart, lv_color_hex(colors.border), LV_PART_MAIN);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    lv_chart_series_t* series = lv_chart_add_series(chart, lv_color_hex(colors.accent), LV_CHART_AXIS_PRIMARY_Y);
    live_.push_back([this, chart, series] {
        const std::vector<float>& levels = model_.analyzer.spectrum;
        const std::uint32_t points = lv_chart_get_point_count(chart);
        for (std::uint32_t i = 0; i < points; ++i) {
            lv_chart_set_value_by_id(chart, series, i, i < levels.size() ? static_cast<int>(levels[i]) : LV_CHART_POINT_NONE);
        }
        lv_chart_refresh(chart);
    });
    live_.back()();
    as_data(label(box, a.span + (a.span.empty() ? "" : "   ") + "-120 ... 0 dBFS", 0, colors.muted));
    lv_obj_t* levels = label(box, tr(as_int(Text::an_levels)), 0, colors.muted);
    lv_label_set_long_mode(levels, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(levels, LV_PCT(100));
    waterfall();
}

// Where the receiver of the analyzer listens. The buttons change what is shown; nothing is sent until "Tune" and its
// confirmation. Reception only.
void Ui::build_tuner(bool dab) {
    const Palette& colors = theme(model_.settings.theme);
    const AnalyzerView& a = model_.analyzer;
    const Tuning& t = a.tuning;
    if (!a.loaded || a.dab != dab || !a.enabled || !t.known) {
        return;
    }
    const bool permitted = model_.may_change && editing(model_.settings, Editing::Analyzer) && (!model_.user.empty() || !model_.pin_mode);
    const bool open = t.tunable && permitted && model_.tune_write != WritePhase::Sending;
    const double hz = tune_hz_.value_or(t.frequency_hz);
    const double span = tune_span_.value_or(t.sample_rate_hz);
    const double gain = tune_gain_.value_or(t.gain_db);
    const bool changed = tune_hz_ || tune_span_ || tune_gain_;
    lv_obj_t* box = card(tr(as_int(Text::tn_title)), changed ? colors.accent : colors.border);
    label(box, tr(as_int(Text::tn_receive_only)), 0, colors.muted);
    char text[64];
    std::snprintf(text, sizeof text, "%.3f MHz", hz / 1e6);
    lv_obj_set_style_text_font(label(box, text, 2, changed ? colors.warning : colors.text), &lv_font_montserrat_32, 0);
    const auto key = [this, &colors, open](lv_obj_t* parent, const std::string& words, std::function<void()> run, bool here) {
        lv_obj_t* item = button(parent, words, [this, run = std::move(run)] {
            run();
            rebuild();
        }, here ? colors.accent : colors.background, here ? colors.on_accent : colors.text);
        lv_obj_set_style_min_height(item, 52, 0);
        lv_obj_set_style_min_width(item, 84, 0);
        if (!open) {
            lv_obj_add_state(item, LV_STATE_DISABLED);
        }
        return item;
    };
    lv_obj_t* steps = row(box);
    for (const double step : {-1e6, -1e5, 1e5, 1e6}) {
        std::snprintf(text, sizeof text, "%+.1f", step / 1e6);
        key(steps, text, [this, hz, step] { tune_hz_ = tune_step(hz, step); }, false);
    }
    if (dab) {
        for (const bool up : {false, true}) {
            const DabBlock& block = dab_block_beside(hz, up);
            const std::string words = std::string(up ? "" : "< ") + block.name + (up ? " >" : "");
            key(steps, words, [this, &block] { tune_hz_ = block.khz * 1000.0; }, false);
        }
    }
    if (!t.spans_hz.empty()) {
        label(box, tr(as_int(Text::tn_width)), 0, colors.muted);
        lv_obj_t* widths = row(box);
        for (const double offered : t.spans_hz) {
            std::snprintf(text, sizeof text, "%.3f", offered / 1e6);
            key(widths, text, [this, offered] { tune_span_ = offered; }, offered == span);
        }
    }
    label(box, tr(as_int(Text::tn_gain)), 0, colors.muted);
    lv_obj_t* gains = row(box);
    key(gains, "-2", [this, gain] { tune_gain_ = std::max(0.5, gain - 2); }, false);
    std::snprintf(text, sizeof text, "%.1f dB", gain);
    as_data(label(gains, text, 1, colors.text));
    key(gains, "+2", [this, gain] { tune_gain_ = std::min(kHighestGainDb, gain + 2); }, false);
    lv_obj_t* send = row(box);
    lv_obj_t* apply = button(send, tr(as_int(Text::tn_apply)), [this] {
        const std::string body = tuning_body(tune_hz_, tune_span_, tune_gain_);
        if (!body.empty()) {
            pending_literal_ = body;
            protect(Question::Tune);
        }
    }, colors.accent, colors.on_accent);
    lv_obj_t* undo = button(send, tr(as_int(Text::tn_undo)), [this] {
        tune_hz_.reset();
        tune_span_.reset();
        tune_gain_.reset();
        rebuild();
    }, colors.background, colors.text);
    for (lv_obj_t* item : {apply, undo}) {
        lv_obj_set_style_min_height(item, 52, 0);
        if (!open || !changed) {
            lv_obj_add_state(item, LV_STATE_DISABLED);
        }
    }
    const auto said = [this, box](Text words, std::uint32_t color) {
        lv_obj_t* why = label(box, tr(as_int(words)), 0, color);
        lv_label_set_long_mode(why, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(why, LV_PCT(100));
    };
    if (!t.tunable) {
        said(Text::tn_not_tunable, colors.muted);
    } else if (!editing(model_.settings, Editing::Analyzer)) {
        said(Text::ed_off_here, colors.warning);
    } else if (!permitted) {
        said(Text::tn_not_allowed, colors.muted);
    } else if (model_.tune_write == WritePhase::Done) {
        said(Text::tn_sent, colors.ok);
    } else if (model_.tune_write == WritePhase::Refused) {
        said(Text::tn_refused, colors.danger);
    }
}

// The latest spectra of the analyzer, one line of the picture each, the newest on top.
void Ui::waterfall() {
    constexpr int kLine = 3;  // pixels of one spectrum
    constexpr int kHigh = static_cast<int>(kWaterfallRows) * kLine;
    const Palette& colors = theme(model_.settings.theme);
    const AnalyzerView& a = model_.analyzer;
    if (a.waterfall.rows == 0 && !a.waterfall.too_large) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::an_waterfall)), colors.border);
    if (a.waterfall.too_large) {
        lv_obj_t* why = label(box, tr(as_int(Text::an_waterfall_large)), 0, colors.warning);
        lv_label_set_long_mode(why, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(why, LV_PCT(100));
        return;
    }
    if (a.simulated || a.waterfall.simulated) {
        label(box, tr(as_int(Text::tile_simulated)), 0, colors.warning);
    }
    lv_obj_update_layout(box);
    const int wide = std::max<int>(lv_obj_get_content_width(box), static_cast<int>(kWaterfallCols));
    waterfall_pixels_.assign(static_cast<std::size_t>(wide) * kHigh, 0);
    waterfall_drawn_ = -2;
    lv_obj_t* canvas = lv_canvas_create(box);
    lv_canvas_set_buffer(canvas, waterfall_pixels_.data(), wide, kHigh, LV_COLOR_FORMAT_RGB565);
    live_.push_back([this, canvas, wide, &colors] {
        const Waterfall& w = model_.analyzer.waterfall;
        if (w.rows == 0 || w.cols == 0 || w.cells.size() < w.rows * w.cols || w.sequence == waterfall_drawn_) {
            return;
        }
        waterfall_drawn_ = w.sequence;
        // weak is the background of the screen, stronger its accent, the strongest the colour of the text
        const auto mix = [](std::uint32_t from, std::uint32_t to, int part) {
            std::uint32_t out = 0;
            for (const int shift : {16, 8, 0}) {
                const int low = static_cast<int>((from >> shift) & 0xFF);
                const int high = static_cast<int>((to >> shift) & 0xFF);
                out |= static_cast<std::uint32_t>(low + (high - low) * part / 127) << shift;
            }
            return out;
        };
        std::uint16_t shades[256];
        for (int i = 0; i < 256; ++i) {
            const std::uint32_t rgb = i < 128 ? mix(colors.background, colors.accent, i) : mix(colors.accent, colors.text, i - 128);
            shades[i] = static_cast<std::uint16_t>(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
        }
        std::fill(waterfall_pixels_.begin(), waterfall_pixels_.end(), shades[0]);
        for (std::size_t y = 0; y < w.rows * kLine && y < static_cast<std::size_t>(kHigh); ++y) {
            std::uint16_t* out = waterfall_pixels_.data() + y * static_cast<std::size_t>(wide);
            const std::uint8_t* cells = w.cells.data() + (y / kLine) * w.cols;
            for (int x = 0; x < wide; ++x) {
                out[x] = shades[cells[static_cast<std::size_t>(x) * w.cols / static_cast<std::size_t>(wide)]];
            }
        }
        lv_obj_invalidate(canvas);
    });
    live_.back()();
    lv_obj_t* newest = label(box, tr(as_int(Text::an_newest)), 0, colors.muted);
    lv_label_set_long_mode(newest, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(newest, LV_PCT(100));
}

// The chart of one of the main quantities, from what the server recorded.
void Ui::build_history() {
    const Palette& colors = theme(model_.settings.theme);
    const int language = model_.settings.language;
    lv_obj_t* quantities = row(content_);
    for (std::size_t i = 0; i < kMainCount; ++i) {
        const bool here = history_quantity_ == i;
        lv_obj_t* item = button(quantities, quantity_name(kMainQuantities[i], language),
                                [this, i] { show_history(i, history_span_); }, here ? colors.accent : colors.surface,
                                here ? colors.on_accent : colors.text);
        lv_obj_set_style_text_font(lv_obj_get_child(item, 0), lv_obj_get_style_text_font(link_label_, LV_PART_MAIN), 0);
        lv_obj_set_style_pad_ver(item, 8, 0);
    }
    lv_obj_t* spans = row(content_);
    for (std::size_t i = 0; i < sizeof kHistorySpans / sizeof kHistorySpans[0]; ++i) {
        const bool here = history_span_ == i;
        button(spans, kHistorySpanNames[i], [this, i] { show_history(history_quantity_, i); },
               here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
    }
    if (!server_page()) {
        return;
    }
    HistoryAsk ask;
    ask.metric = kMainQuantities[history_quantity_];
    ask.span_s = kHistorySpans[history_span_];
    for (const Reading& r : model_.detail.readings) {
        if (r.id == ask.metric) {
            ask.instance = r.instance;
            break;
        }
    }
    if (actions_.watch_history) {
        actions_.watch_history(ask);
    }
    const HistoryView& h = model_.history;
    if (h.of != ask) {
        note("...", colors.muted);  // asked, not answered yet
        return;
    }
    if (!h.loaded || !h.any) {
        note(tr(as_int(Text::hi_none)), colors.muted);
        return;
    }
    if (h.simulated && !model_.detail.simulated) {  // the page already says so
        note(tr(as_int(Text::simulated)), colors.warning);
    }
    const auto written = [&ask, &h](double number) {
        json::Value value;
        value.kind = json::Value::Kind::Number;
        value.number = number;
        return detail::reading_text(ask.metric, h.unit, value);
    };
    lv_obj_t* box = card(quantity_name(ask.metric, language) + (ask.instance.empty() ? "" : "  " + ask.instance), colors.border);
    lv_obj_t* chart = lv_chart_create(box);
    lv_obj_set_size(chart, LV_PCT(100), 220);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 1000);
    lv_chart_set_point_count(chart, static_cast<std::uint32_t>(std::max<std::size_t>(h.values.size(), 2)));
    lv_chart_set_div_line_count(chart, 5, 7);
    lv_obj_set_style_bg_color(chart, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_color(chart, lv_color_hex(colors.border), 0);
    lv_obj_set_style_line_color(chart, lv_color_hex(colors.border), LV_PART_MAIN);
    lv_obj_set_style_size(chart, 5, 5, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart, 3, LV_PART_ITEMS);
    lv_chart_series_t* series = lv_chart_add_series(chart, lv_color_hex(colors.accent), LV_CHART_AXIS_PRIMARY_Y);
    // the lowest and the highest are a little inside the frame; a flat line is in the middle
    const double margin = h.high > h.low ? (h.high - h.low) * 0.05 : 1.0;
    const double bottom = h.low - margin;
    const double height = h.high + margin - bottom;
    for (std::size_t i = 0; i < h.values.size(); ++i) {
        const float value = h.values[i];
        lv_chart_set_value_by_id(chart, series, static_cast<std::uint32_t>(i),
                                 std::isnan(value) ? LV_CHART_POINT_NONE : static_cast<int>((value - bottom) / height * 1000));
    }
    lv_chart_refresh(chart);
    as_data(label(box, h.from + "  >  " + h.to, 0, colors.muted));
    line(box, tr(as_int(Text::hi_lowest)), written(h.low), colors.text);
    line(box, tr(as_int(Text::hi_highest)), written(h.high), colors.text);
    if (h.thinned) {
        lv_obj_t* gathered = label(box, tr(as_int(Text::hi_gathered)), 0, colors.muted);
        lv_label_set_long_mode(gathered, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(gathered, LV_PCT(100));
    }
}

// The emergency warning: only with the switch of the screen on. What it says is what the server says.
void Ui::build_ews() {
    if (!model_.settings.ews_screen) {
        return;
    }
    const Palette& colors = theme(model_.settings.theme);
    const EwsView& e = model_.ews;
    lv_obj_t* box = card(tr(as_int(Text::ews_title)), e.active ? colors.danger : colors.border);
    if (!e.offered) {
        wrapped(box, tr(as_int(e.loaded ? Text::ews_server_off : Text::ews_no_server)), colors.muted);
        return;
    }
    label(box, tr(as_int(e.active ? Text::ews_active : Text::ews_idle)), 1, e.active ? colors.danger : colors.text);
    if (e.simulated) {
        label(box, tr(as_int(Text::simulated)), 0, colors.warning);
    }
    if (e.active && !e.actor.empty()) {
        as_data(label(box, e.actor + (e.until.empty() ? "" : "  >  " + e.until), 0, colors.muted));
    }
    if (model_.ews_write == WritePhase::Refused) {
        wrapped(box, tr(as_int(Text::mx_refused)), colors.warning);
        if (!model_.ews_why.empty()) {
            as_data(wrapped(box, model_.ews_why, colors.muted));
        }
    }
    if (model_.user.empty() && model_.pin_mode) {
        wrapped(box, tr(as_int(Text::ews_sign_in)), colors.muted);
        return;
    }
    button(box, tr(as_int(e.active ? Text::ews_end : Text::ews_launch)),
           [this, active = e.active] { protect(active ? Question::EwsStop : Question::EwsStart); },
           e.active ? colors.accent : colors.danger, e.active ? colors.on_accent : 0xFFFFFF);
}

// The check before putting the unit to work, as the Validation screen of Studio.
void Ui::build_preflight() {
    const PreflightView& p = model_.preflight;
    if (!p.loaded) {
        return;
    }
    const Palette& colors = theme(model_.settings.theme);
    const int language = model_.settings.language;
    lv_obj_t* box = card(tr(as_int(Text::val_title)), colors.border);
    label(box, tr(as_int(p.ready ? Text::val_ready : Text::val_not_ready)), 1, p.ready ? colors.ok : colors.warning);
    if (p.simulated) {
        label(box, tr(as_int(Text::simulated)), 0, colors.warning);
    }
    for (const PreflightCheck& check : p.checks) {
        const Text name = check_text(check.id);
        const std::string said = name == Text::count ? condition_text(check.id, language) : std::string(tr(as_int(name)));
        const Text result = result_text(check.result);
        line(box, said, result == Text::count ? check.result : std::string(tr(as_int(result))),
             check.result == "PASS" ? colors.ok : (check.result == "BLOCK" ? colors.danger : colors.muted));
    }
}

// Who made the software of the screen and where its source is.
void Ui::build_about() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = card(tr(as_int(Text::nav_about)), colors.border);
    line(box, tr(as_int(Text::ab_author)), "JuanenRac (Electro Hobby 3D)", colors.text);
    line(box, tr(as_int(Text::ab_license)), "GPL-3.0-or-later", colors.text);
    line(box, tr(as_int(Text::ab_source)), "github.com/JuanenRac/SYNWAVE-HMI", colors.text);
}

void Ui::build_system() {
    const Palette& colors = theme(model_.settings.theme);
    build_programs();
    lv_obj_t* screen = card(tr(as_int(Text::sys_screen)), colors.border);
    line(screen, tr(as_int(Text::version)), model_.version, colors.text);
    line(screen, tr(as_int(Text::about_board)), model_.board, colors.text);
    line(screen, tr(as_int(Text::uptime)), shown_uptime(model_.uptime_s), colors.text);
    line(screen, tr(as_int(Text::memory)), std::to_string(model_.free_kb), colors.text);
    line(screen, tr(as_int(Text::about_link)), std::to_string(model_.dropped_frames), colors.text);
    build_about();

    lv_obj_t* server = card(tr(as_int(Text::nav_server)), colors.border);
    const Details& d = model_.detail;
    if (!model_.server_set || !d.valid) {
        const std::string cause = why_words();
        const std::string plain = tr(as_int(model_.server_set ? Text::no_answer : Text::net_needed));
        lv_obj_t* why = label(server, cause.empty() || model_.why == LinkWhy::NoServer ? plain : cause, 0, colors.muted);
        lv_label_set_long_mode(why, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(why, LV_PCT(100));
    } else {
        line(server, tr(as_int(Text::health)), d.health, colors.text);
        line(server, tr(as_int(Text::server_version)), d.server_version.empty() ? "-" : d.server_version, colors.text);
        line(server, tr(as_int(Text::generation)), d.generation < 0 ? "-" : std::to_string(d.generation), colors.text);
        if (d.simulated) {
            label(server, tr(as_int(Text::simulated)), 0, colors.warning);
        }
    }

    // the screen and the server side by side, so that the protected actions below fit without scrolling
    build_account();
    lv_obj_t* pair = row(content_);
    lv_obj_set_flex_flow(pair, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pair, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    for (lv_obj_t* half : {screen, server}) {
        lv_obj_set_parent(half, pair);
        lv_obj_set_flex_grow(half, 1);
    }

    lv_obj_t* guarded = card(tr(as_int(Text::word_protected)), colors.accent);
    lv_obj_t* actions = row(guarded);
    lv_obj_t* restart = button(actions, tr(as_int(Text::restart)), [this] { ask_code(Question::Restart); }, colors.accent,
                               colors.on_accent);
    lv_obj_t* reset = button(actions, tr(as_int(Text::reset)), [this] { ask_code(Question::Reset); }, colors.accent,
                             colors.on_accent);
    if (!model_.code_set || !model_.can_restart) {
        lv_obj_add_state(restart, LV_STATE_DISABLED);
    }
    if (!model_.code_set) {
        lv_obj_add_state(reset, LV_STATE_DISABLED);
    }
    code_line(guarded);
    button(content_, tr(as_int(Text::setup_title)), [this] { show(Page::Setup); }, colors.surface, colors.text);

    note("Copyright (C) JuanenRac (Electro Hobby 3D)  -  GPL-3.0-or-later", colors.muted);
    note(tr(as_int(Text::no_transmit)), colors.text);
}

}  // namespace synwave::hmi
