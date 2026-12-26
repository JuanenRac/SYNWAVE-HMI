// =============================================================================
// SYNWAVE - main/ui_clock.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The window of the clock: the time zone, the internet time of the computer and its time server. The computer keeps
// them and decides; the screen only asks.
#include <string>
#include <vector>

#include "themes.hpp"
#include "ui.hpp"

namespace synwave::hmi {

namespace {
constexpr int kWide = 1024;
constexpr int kHigh = 600;
constexpr int kTop = 56;  // the bar on top stays uncovered: stop and mute are never out of reach

int as_int(Text id) { return static_cast<int>(id); }

std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& line : lines) {
        out += out.empty() ? line : "\n" + line;
    }
    return out;
}
}

std::string Ui::clock_key() const {
    const ClockView& clock = model_.clock;
    return std::to_string(clock.valid) + std::to_string(clock.synced) + std::to_string(clock.internet) + clock.zone_chosen + '|' +
           clock.machine_zone + '|' + clock.ntp_server + std::to_string(model_.zones == nullptr ? 0 : model_.zones->size()) +
           std::to_string(static_cast<int>(model_.clock_write)) + std::to_string(model_.pin_mode) + model_.user + clock_region_;
}

void Ui::clock_order(const std::string& parameters) {
    if (actions_.clock) {
        actions_.clock(parameters);
    }
}

void Ui::clock_window() {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    const ClockView& clock = model_.clock;
    clock_shown_ = clock_key();
    dialog_ = lv_obj_create(lv_screen_active());
    lv_obj_set_size(dialog_, kWide, kHigh - kTop);
    lv_obj_set_pos(dialog_, 0, kTop);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_style_pad_all(dialog_, 16, 0);
    lv_obj_set_style_pad_row(dialog_, 14, 0);
    lv_obj_set_flex_flow(dialog_, LV_FLEX_FLOW_COLUMN);

    lv_obj_t* head = row(dialog_);
    label(head, tr(as_int(Text::ck_title)), 1, colors.text);
    clock_now_ = label(head, "", 1, colors.text);
    clock_state_ = label(head, "", 0, colors.warning);
    lv_obj_t* close = button(head, LV_SYMBOL_CLOSE,
                             [this] {
                                 clock_region_.clear();
                                 close_dialog();
                             },
                             colors.border, 0xFFFFFF);
    lv_obj_set_style_text_font(lv_obj_get_child(close, 0), &lv_font_montserrat_32, 0);
    clock_show_time();

    const bool may = !model_.pin_mode || !model_.user.empty();
    if (!may) {
        label(dialog_, tr(as_int(Text::sign_to_change)), 0, colors.warning);
    } else if (model_.clock_write == WritePhase::Refused) {
        label(dialog_, tr(as_int(Text::ck_refused)), 0, colors.danger);
    }
    const auto enable = [may](lv_obj_t* object) {
        if (!may) {
            lv_obj_add_state(object, LV_STATE_DISABLED);
        }
    };
    const auto dropdown = [this, &colors, &enable](lv_obj_t* parent, const std::string& options, std::size_t chosen, int width) {
        lv_obj_t* pick = lv_dropdown_create(parent);
        lv_dropdown_set_options(pick, options.c_str());
        lv_dropdown_set_selected(pick, static_cast<std::uint32_t>(chosen));
        lv_obj_set_width(pick, width);
        lv_obj_set_style_text_font(pick, font_of_screen(1), LV_PART_MAIN);
        lv_obj_set_style_text_font(lv_dropdown_get_list(pick), font_of_screen(1), 0);
        lv_obj_set_style_text_font(pick, &lv_font_montserrat_24, LV_PART_INDICATOR);
        for (lv_obj_t* part : {pick, lv_dropdown_get_list(pick)}) {
            lv_obj_set_style_bg_color(part, lv_color_hex(colors.background), 0);
            lv_obj_set_style_text_color(part, lv_color_hex(colors.text), 0);
            lv_obj_set_style_border_color(part, lv_color_hex(colors.border), 0);
        }
        enable(pick);
        return pick;
    };

    label(dialog_, tr(as_int(Text::ck_zone)), 0, colors.muted);
    lv_obj_t* zone_line = row(dialog_);
    const std::vector<std::string> none;
    const std::vector<std::string>& zones = model_.zones == nullptr ? none : *model_.zones;
    // the first choice is the zone of the computer, as shipped
    std::vector<std::string> regions = zone_regions(zones);
    const std::string region = !clock_region_.empty() ? clock_region_
                               : clock.zone_chosen.empty() ? std::string()
                                                           : zone_region(clock.zone_chosen);
    std::size_t at = 0;
    for (std::size_t i = 0; i < regions.size(); ++i) {
        if (regions[i] == region) {
            at = i + 1;
        }
    }
    std::vector<std::string> first = {std::string(tr(as_int(Text::ck_auto))) + ": " + clock.machine_zone};
    first.insert(first.end(), regions.begin(), regions.end());
    lv_obj_t* area = dropdown(zone_line, joined(first), clock_region_ == "-" ? 0 : at, 470);
    bind(area, LV_EVENT_VALUE_CHANGED, [this, regions](lv_obj_t* object) {
        const std::uint32_t chosen = lv_dropdown_get_selected(object);
        if (chosen == 0) {
            clock_region_.clear();
            clock_order("{\"zone\":\"\"}");
        } else if (chosen <= regions.size()) {
            clock_region_ = regions[chosen - 1];  // the place is chosen next
        }
        clock_window();
    });
    if (at > 0) {
        const std::vector<std::string> places = zones_of(zones, region);
        std::vector<std::string> words = {"..."};
        std::size_t here = 0;
        for (std::size_t i = 0; i < places.size(); ++i) {
            words.push_back(zone_place(places[i]));
            if (places[i] == clock.zone_chosen) {
                here = i + 1;
            }
        }
        lv_obj_t* place = dropdown(zone_line, joined(words), here, 470);
        bind(place, LV_EVENT_VALUE_CHANGED, [this, places](lv_obj_t* object) {
            const std::uint32_t chosen = lv_dropdown_get_selected(object);
            if (chosen >= 1 && chosen <= places.size()) {
                clock_region_.clear();
                clock_order("{\"zone\":" + json::quote(places[chosen - 1]) + "}");
            }
        });
    }
    // where the time comes from: the one in use is filled
    label(dialog_, tr(as_int(Text::ck_source)), 0, colors.muted);
    lv_obj_t* sources = row(dialog_);
    const auto source = [this, &colors, &enable, &clock, sources](Text words, bool internet) {
        const bool here = clock.internet == internet;
        enable(button(sources, tr(as_int(words)),
                      [this, internet] { clock_order(internet ? "{\"internet\":true}" : "{\"internet\":false}"); },
                      here ? colors.accent : colors.border, here ? colors.on_accent : 0xFFFFFF));
    };
    source(Text::ck_internet, true);
    source(Text::ck_computer, false);
    if (clock.internet) {
        label(dialog_, tr(as_int(Text::ck_ntp)), 0, colors.muted);
        lv_obj_t* server = row(dialog_);
        lv_obj_t* name = field(server, clock.ntp_server, false, 120);
        enable(name);
        lv_obj_t* keep = button(server, LV_SYMBOL_OK,
                                [this, name] {
                                    const std::string typed = lv_textarea_get_text(name);
                                    if (!typed.empty()) {
                                        clock_order("{\"ntp_server\":" + json::quote(typed) + "}");
                                    }
                                },
                                colors.accent, colors.on_accent);
        lv_obj_set_style_text_font(lv_obj_get_child(keep, 0), &lv_font_montserrat_32, 0);
        enable(keep);
    }
}

// The time and whether it can be trusted, written again in place.
void Ui::clock_show_time() {
    if (clock_now_ == nullptr) {
        return;
    }
    const std::string now = clock_words(model_.clock_minute);
    lv_label_set_text(clock_now_, now.empty() ? "--:--" : (now + "  " + model_.clock.zone).c_str());
    lv_label_set_text(clock_state_, now.empty() || !model_.clock.synced ? tr(as_int(Text::ck_unsynced)) : "");
}

// Called with every new model. Never under a person who is choosing or typing.
void Ui::clock_refresh() {
    if (dialog_ == nullptr || clock_shown_.empty()) {
        return;
    }
    const bool typing = keyboard_ != nullptr && !lv_obj_has_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
    const bool choosing = lv_obj_get_child_count(lv_screen_active()) > 0 && dropdown_open(dialog_);
    if (!typing && !choosing && clock_key() != clock_shown_) {
        clock_window();
    } else {
        clock_show_time();
    }
}

bool Ui::dropdown_open(lv_obj_t* parent) {
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t* child = lv_obj_get_child(parent, static_cast<std::int32_t>(i));
        if ((lv_obj_check_type(child, &lv_dropdown_class) && lv_dropdown_is_open(child)) || dropdown_open(child)) {
            return true;
        }
    }
    return false;
}

}  // namespace synwave::hmi
