// =============================================================================
// SYNWAVE - main/ui_data.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The pages that show what the network server reports (transmitter, audio, DAB, RDS, alarms) and the system page.
// Nothing here sends an order to the server. What the server does not report is said to be missing.
#include <string_view>

#include "readings_view.hpp"
#include "screen_text.hpp"
#include "themes.hpp"
#include "ui.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);
LV_FONT_DECLARE(synwave_font_latin_l);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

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
    lv_obj_set_style_border_width(box, 2, 0);
    lv_obj_set_style_radius(box, 8, 0);
    lv_obj_set_style_pad_all(box, 14, 0);
    lv_obj_set_style_pad_row(box, 8, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    if (!title.empty()) {
        label(box, title, 1, colors.text);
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

// The main readings of the equipment, on the first page.
void Ui::build_tiles() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* grid = row(content_);
    lv_obj_set_style_pad_column(grid, 10, 0);
    constexpr const char* kTiles[] = {"pa.forward_power",      "pa.reflected_power", "pa.vswr",
                                      "pa.module_temperature", "supply.total_power", "frequency.carrier"};
    for (const char* id : kTiles) {
        lv_obj_t* box = lv_obj_create(grid);
        lv_obj_set_size(box, 260, 112);
        lv_obj_set_style_bg_color(box, lv_color_hex(colors.surface), 0);
        lv_obj_set_style_border_color(box, lv_color_hex(colors.border), 0);
        lv_obj_set_style_border_width(box, 2, 0);
        lv_obj_set_style_radius(box, 8, 0);
        lv_obj_set_style_pad_all(box, 6, 0);
        lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
        const auto one_line = [](lv_obj_t* object) {
            lv_label_set_long_mode(object, LV_LABEL_LONG_DOT);
            lv_obj_set_size(object, LV_PCT(100), lv_font_get_line_height(lv_obj_get_style_text_font(object, LV_PART_MAIN)));
        };
        lv_obj_t* name = label(box, quantity_name(id, model_.settings.language), 0, colors.muted);
        one_line(name);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_t* value = label(box, "", 1, colors.text);
        lv_obj_set_style_text_font(value, &synwave_font_latin_l, 0);
        live(value, [this, id, value, &colors] {
            const std::string words = tile_of(model_.detail, id, model_.settings.language).value;
            // the large letters only for what fits in them
            lv_obj_set_style_text_font(value, words.size() <= 8 ? &synwave_font_latin_l : &synwave_font_latin_m, 0);
            return std::make_pair(words, colors.text);
        });
        lv_obj_align(value, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_t* note = label(box, "", 0, colors.warning);
        one_line(note);
        live(note, [this, id, &colors] {
            const Tile tile = tile_of(model_.detail, id, model_.settings.language);
            return std::make_pair(tile.note, tile.warn ? colors.warning : colors.muted);
        });
        lv_obj_align(note, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }
}

// One reading with its name, its value as it arrives and what has to be said about it.
void Ui::reading_line(lv_obj_t* parent, const Reading& reading) {
    const Palette& colors = theme(model_.settings.theme);
    const std::string id = reading.id;
    const std::string instance = reading.instance;
    line(parent, quantity_name(id, model_.settings.language) + (instance.empty() ? "" : "  " + instance), "-", colors.text);
    lv_obj_t* value = lv_obj_get_child(lv_obj_get_child(parent, -1), 1);
    live(value, [this, id, instance, &colors] {
        const int language = model_.settings.language;
        for (const Reading& r : model_.detail.readings) {
            if (r.id == id && r.instance == instance) {
                const std::string note = reading_note(r, language);
                return std::make_pair(reading_value(r, language) + (note.empty() ? "" : "  (" + note + ")"),
                                      r.quality == "VALID" ? colors.text : colors.warning);
            }
        }
        return std::make_pair(std::string("-"), colors.warning);
    });
}

bool Ui::server_page() {
    const Palette& colors = theme(model_.settings.theme);
    if (!model_.server_set) {
        note(tr(as_int(Text::net_needed)), colors.warning);
        return false;
    }
    if (model_.audit_only) {
        note(tr(as_int(Text::audit_only)), colors.warning);
        return false;
    }
    if (!model_.detail.valid) {
        note(tr(as_int(Text::no_answer)), colors.warning);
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
    lv_obj_t* box = card("", colors.border);
    said(box, Text::tx_state, d.tx_state);
    said(box, Text::rf_condition, d.rf);
    said(box, Text::tx_permission, d.transmit);
    std::string blockers;
    for (const std::string& blocker : d.blockers) {
        blockers += (blockers.empty() ? "" : "\n") + condition_text(blocker, model_.settings.language);
    }
    if (!blockers.empty()) {
        line(box, tr(as_int(Text::tx_blockers)), blockers, colors.text);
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
    lv_obj_t* values = card("", colors.border);
    bool any = false;
    for (const Reading& r : model_.detail.readings) {
        if (in_part(r, kPowerParts[power_part_])) {
            any = true;
            reading_line(values, r);
        }
    }
    if (!any) {
        label(values, tr(as_int(Text::not_reported)), 0, colors.muted);
    }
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
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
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

void Ui::build_fm() {
    wave_tabs({Text::tab_signal, Text::audio_in, Text::nav_rds}, fm_tab_, [this](std::size_t tab) { show_fm(tab); });
    if (!server_page()) {
        return;
    }
    std::vector<int> numbers;
    for (const FmChannel& c : model_.detail.fm) {
        numbers.push_back(c.number);
    }
    const std::size_t at = channel_tabs(numbers);
    wave_head(true, at);
    wave_cards(true, at, fm_tab_);
    if (fm_tab_ == 0) {
        spectrum(at);
    }
}

void Ui::build_dab() {
    wave_tabs({Text::tab_multiplex, Text::services, Text::tab_outputs}, dab_tab_,
              [this](std::size_t tab) { show_dab(tab); });
    if (!server_page()) {
        return;
    }
    std::vector<int> numbers;
    for (const DabChannel& c : model_.detail.dab) {
        numbers.push_back(c.number);
    }
    const std::size_t at = channel_tabs(numbers);
    wave_head(false, at);
    wave_cards(false, at, dab_tab_);
}

void Ui::build_alarms() {
    const Palette& colors = theme(model_.settings.theme);
    if (!server_page()) {
        return;
    }
    const Details& d = model_.detail;
    if (d.alarms.empty()) {
        note(tr(as_int(Text::al_none)), colors.ok);
        return;
    }
    note(std::string(tr(as_int(Text::al_history))) + "  (" + std::to_string(d.active_alarms) + " / " +
             std::to_string(d.total_alarms) + ")",
         colors.muted);
    for (const AlarmRow& a : d.alarms) {
        lv_obj_t* box = card("", a.active ? severity_color(colors, a.severity) : colors.border);
        as_data(label(box, a.code + "   " + a.severity + "   " + a.source, 0, colors.text));
        std::string state = tr(as_int(a.active ? Text::al_active : Text::al_closed));
        if (a.latched) {
            state += std::string("  -  ") + tr(as_int(Text::al_latched));
        }
        label(box, state, 0, a.active ? severity_color(colors, a.severity) : colors.muted);
        as_data(label(box, a.started + "  >  " + a.updated, 0, colors.muted));
        if (!a.acknowledged_by.empty()) {
            label(box, std::string(tr(as_int(Text::al_ack))) + ": " + a.acknowledged_by, 0, colors.muted);
        }
    }
}

void Ui::build_system() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* screen = card(tr(as_int(Text::sys_screen)), colors.border);
    line(screen, tr(as_int(Text::version)), model_.version, colors.text);
    line(screen, tr(as_int(Text::about_board)), model_.board, colors.text);
    line(screen, tr(as_int(Text::uptime)), shown_uptime(model_.uptime_s), colors.text);
    line(screen, tr(as_int(Text::memory)), std::to_string(model_.free_kb), colors.text);
    line(screen, tr(as_int(Text::about_link)), std::to_string(model_.dropped_frames), colors.text);

    lv_obj_t* server = card(tr(as_int(Text::nav_server)), colors.border);
    const Details& d = model_.detail;
    if (!model_.server_set || !d.valid) {
        lv_obj_t* why = label(server, tr(as_int(model_.server_set ? Text::no_answer : Text::net_needed)), 0, colors.muted);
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

    note("Copyright (C) JuanenRac (Electro Hobby 3D)  -  GPL-3.0-or-later", colors.muted);
    note(tr(as_int(Text::no_transmit)), colors.text);
}

}  // namespace synwave::hmi
