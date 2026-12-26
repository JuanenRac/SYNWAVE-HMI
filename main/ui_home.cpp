// =============================================================================
// SYNWAVE - main/ui_home.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The first page (gauges, audio meters, a trend), the menu of big buttons, the signal path and the About page. Like the
// other pages they see only the Model and the Actions of ui.hpp, whatever carries the data: the USB link with the
// compute module or a server over the network. A figure that nobody reported is a dash and a dark gauge, never a zero.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

#include "logo/logo_images.hpp"
#include "meter_widget.hpp"
#include "readings_view.hpp"
#include "screen_text.hpp"
#include "themes.hpp"
#include "logo/rds_logo.hpp"
#include "ui.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);
LV_FONT_DECLARE(synwave_font_latin_l);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

constexpr std::uint32_t kTrendEveryMs = 2000;
constexpr int kArcSteps = 1000;
constexpr float kMaxFmDeviationHz = 75000.0f;  // of broadcast FM

// The number of the first valid reading of a quantity; nothing when there is none.
std::optional<float> number_of(const Details& d, const char* id) {
    if (!d.valid) {
        return std::nullopt;
    }
    for (const Reading* r : readings_of(d, id)) {
        if (r->quality == "VALID" && !r->value.empty()) {
            char* end = nullptr;
            const float value = std::strtof(r->value.c_str(), &end);
            if (end != r->value.c_str() && std::isfinite(value)) {
                return value;
            }
        }
    }
    return std::nullopt;
}

// The top of a scale that has no fixed one: the first round figure that holds the value.
float round_above(float value) {
    for (const float top : {100.0f, 300.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f}) {
        if (value <= top * 0.9f) {
            return top;
        }
    }
    return 50000.0f;
}

struct GaugeKind {
    const char* id;
    Text name;
    float low, high;  // high 0: chosen from what is read
    const char* unit;
    float shown;      // the scale is written divided by this
};

constexpr GaugeKind kGauges[] = {
    {"pa.forward_power", Text::tile_fwd, 0.0f, 0.0f, "W", 1.0f},
    {"pa.vswr", Text::tile_vswr, 1.0f, 3.0f, "", 1.0f},
    {"pa.module_temperature", Text::tile_temp, 0.0f, 100.0f, "\xC2\xB0" "C", 1.0f},
    {"fm.deviation_peak", Text::tile_peak, 0.0f, 100000.0f, "kHz", 1000.0f},
    {"dab.capacity_used", Text::tile_cu, 0.0f, 864.0f, "CU", 1.0f},
};
constexpr std::size_t kFmGauge = 3;
constexpr std::size_t kDabGauge = 4;

lv_obj_t* panel(lv_obj_t* parent, int width, int height, const Palette& colors) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_set_size(box, width, height);
    lv_obj_set_style_bg_color(box, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(box, lv_color_hex(colors.border), 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_radius(box, 12, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    return box;
}

lv_obj_t* icon_of(lv_obj_t* parent, const char* symbol, const lv_font_t* font, std::uint32_t color) {
    lv_obj_t* object = lv_label_create(parent);
    lv_label_set_text(object, symbol);
    lv_obj_set_style_text_font(object, font, 0);
    lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
    return object;
}

}  // namespace

lv_obj_t* Ui::icon_button(lv_obj_t* parent, const char* symbol, const std::string& value, std::function<void()> action,
                          std::uint32_t fill, std::uint32_t ink) {
    lv_obj_t* item = button(parent, value, std::move(action), fill, ink);
    lv_obj_t* words = lv_obj_get_child(item, 0);
    lv_obj_t* icon = icon_of(item, symbol, &lv_font_montserrat_24, ink);
    lv_obj_move_to_index(icon, 0);
    lv_obj_set_flex_flow(item, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(item, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(item, 14, 0);
    lv_obj_align(words, LV_ALIGN_DEFAULT, 0, 0);
    return item;
}

void Ui::show_status(bool all) {
    status_all_ = all;
    show(Page::Status);
}

// Kept by the screen itself while it runs, one point each two seconds: what it saw, not what the server recorded.
void Ui::sample_trend() {
    const std::uint32_t now = lv_tick_get();
    if (trend_count_ != 0 && now - trend_at_ < kTrendEveryMs) {
        return;
    }
    const std::optional<float> value = number_of(model_.detail, "pa.forward_power");
    if (!value && trend_count_ == 0) {
        return;
    }
    trend_at_ = now;
    if (trend_count_ == trend_.size()) {
        std::move(trend_.begin() + 1, trend_.end(), trend_.begin());
        --trend_count_;
    }
    trend_[trend_count_++] = value ? static_cast<std::int32_t>(std::lround(*value)) : LV_CHART_POINT_NONE;
}

void Ui::gauge(lv_obj_t* parent, std::size_t index) {
    const Palette& colors = theme(model_.settings.theme);
    const GaugeKind& kind = kGauges[index];
    lv_obj_t* box = panel(parent, 214, 214, colors);
    for (std::size_t at = 0; at < kMainCount; ++at) {
        if (std::string_view(kMainQuantities[at]) == kind.id) {
            bind(box, LV_EVENT_CLICKED, [this, at](lv_obj_t*) { show_history(at, history_span_); });
        }
    }
    lv_obj_t* name = label(box, tr(as_int(kind.name)), 0, colors.muted);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_set_size(name, 204, lv_font_get_line_height(lv_obj_get_style_text_font(name, LV_PART_MAIN)));
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 6);

    lv_obj_t* arc = lv_arc_create(box);
    lv_obj_set_size(arc, 166, 166);
    lv_obj_align(arc, LV_ALIGN_TOP_MID, 0, 40);
    lv_arc_set_bg_angles(arc, 135, 45);
    lv_arc_set_range(arc, 0, kArcSteps);
    lv_arc_set_value(arc, 0);
    lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc, 14, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 14, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(colors.background), LV_PART_MAIN);

    lv_obj_t* value = label(arc, "-", 1, colors.text);
    lv_obj_t* said = label(arc, "", 0, colors.warning);
    lv_obj_t* scale = label(box, "", 0, colors.muted);
    lv_obj_set_style_text_font(scale, &synwave_font_latin_s, 0);
    live(value, [this, index, arc, value, said, scale, &colors] {
        const GaugeKind& shown = kGauges[index];
        const std::optional<float> read = number_of(model_.detail, shown.id);
        float high = shown.high;
        if (high == 0.0f) {
            // it only grows while the screen runs, so that the needle does not jump with the scale
            gauge_top_ = std::max(gauge_top_, round_above(read.value_or(0.0f)));
            high = gauge_top_;
        }
        const float part = read ? std::clamp((*read - shown.low) / (high - shown.low), 0.0f, 1.0f) : 0.0f;
        lv_arc_set_value(arc, static_cast<std::int32_t>(std::lround(part * kArcSteps)));
        const bool over = read && std::string_view(shown.id) == "fm.deviation_peak" && *read > kMaxFmDeviationHz;
        lv_obj_set_style_arc_color(arc, lv_color_hex(over ? colors.warning : colors.accent), LV_PART_INDICATOR);
        lv_obj_set_style_arc_opa(arc, read ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_INDICATOR);
        const Tile tile = tile_of(model_.detail, shown.id, model_.settings.language);
        std::string words = "-";
        if (read) {
            const auto found = readings_of(model_.detail, shown.id);
            if (std::string_view(shown.id) == "fm.deviation_peak") {
                char figure[24];
                std::snprintf(figure, sizeof figure, "%.1f kHz", static_cast<double>(*read) / 1000.0);
                words = figure;
            } else {
                words = found.front()->value;
            }
        }
        std::string note;
        if (readings_of(model_.detail, shown.id).empty()) {
            note = "";
        } else if (tile.warn) {
            note = tile.note;
        }
        if (note != lv_label_get_text(said)) {
            lv_label_set_text(said, note.c_str());
        }
        lv_obj_align(value, LV_ALIGN_CENTER, 0, -8);
        lv_obj_align(said, LV_ALIGN_CENTER, 0, 24);
        const std::string range = std::to_string(static_cast<int>(shown.low / shown.shown)) + " - " +
                                  std::to_string(static_cast<int>(high / shown.shown)) + (shown.unit[0] == '\0' ? "" : " ") + shown.unit;
        if (range != lv_label_get_text(scale)) {
            lv_label_set_text(scale, range.c_str());
        }
        lv_obj_align(scale, LV_ALIGN_BOTTOM_MID, 0, -4);
        return std::make_pair(words, read ? colors.text : colors.muted);
    });
}

// The two channels of the FM audio input as segmented meters.
void Ui::audio_meters(lv_obj_t* parent) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = panel(parent, 530, 140, colors);
    lv_obj_t* title = label(box, tr(as_int(Text::home_audio)), 0, colors.muted);
    lv_obj_set_pos(title, 12, 6);
    constexpr int kBarWidth = 456;
    lv_obj_t* bars[2] = {};
    for (int side = 0; side < 2; ++side) {
        lv_obj_t* letter = label(box, side == 0 ? "L" : "R", 1, colors.text);
        lv_obj_set_pos(letter, 14, 34 + side * 38);
        bars[side] = meter_bar_create(box, kBarWidth, 28);
        lv_obj_set_pos(bars[side], 48, 34 + side * 38);
    }
    lv_obj_set_pos(meter_scale_create(box, kBarWidth, colors.muted, &synwave_font_latin_s), 28, 110);
    lv_obj_t* left = bars[0];
    lv_obj_t* right = bars[1];
    live_.push_back([this, left, right] {
        const std::optional<float> l = number_of(model_.detail, "fm.audio_level_left");
        const std::optional<float> r = number_of(model_.detail, "fm.audio_level_right");
        meter_bar_set(left, l, l);
        meter_bar_set(right, r, r);
    });
    live_.back()();
}

void Ui::trend_card(lv_obj_t* parent) {
    const Palette& colors = theme(model_.settings.theme);
    const int width = shows(Page::Fm) ? 342 : 880;
    lv_obj_t* box = panel(parent, width, 140, colors);
    bind(box, LV_EVENT_CLICKED, [this](lv_obj_t*) { show_history(0, history_span_); });
    lv_obj_t* title = label(box, tr(as_int(Text::tile_fwd)), 0, colors.muted);
    lv_obj_set_pos(title, 12, 6);
    lv_obj_t* chart = lv_chart_create(box);
    lv_obj_set_size(chart, width - 24, 96);
    lv_obj_set_pos(chart, 12, 36);
    lv_obj_remove_flag(chart, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(chart, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_pad_all(chart, 4, 0);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart, 3, LV_PART_ITEMS);
    lv_obj_set_style_line_color(chart, lv_color_hex(colors.border), LV_PART_MAIN);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_div_line_count(chart, 3, 0);
    lv_chart_set_point_count(chart, static_cast<std::uint32_t>(trend_.size()));
    lv_chart_series_t* series = lv_chart_add_series(chart, lv_color_hex(colors.accent), LV_CHART_AXIS_PRIMARY_Y);
    live_.push_back([this, chart, series] {
        for (std::size_t i = 0; i < trend_.size(); ++i) {
            // the newest point at the right end
            const std::size_t empty = trend_.size() - trend_count_;
            lv_chart_set_value_by_id(chart, series, static_cast<std::uint32_t>(i), i < empty ? LV_CHART_POINT_NONE : trend_[i - empty]);
        }
        lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, static_cast<std::int32_t>(gauge_top_));
        lv_chart_refresh(chart);
    });
    live_.back()();
}

void Ui::build_status() {
    const Palette& colors = theme(model_.settings.theme);
    const bool readings = model_.server_set && !model_.audit_only && model_.detail.valid;
    if (readings) {
        // the state is in the bar; the page is for the readings
        lv_obj_set_style_pad_all(content_, 2, 0);
        lv_obj_set_style_pad_ver(content_, 8, 0);
        lv_obj_set_style_pad_row(content_, 8, 0);
    } else {
        std::pair<Text, std::uint32_t> state{Text::st_unknown, colors.muted};
        const char* symbol = LV_SYMBOL_WARNING;
        switch (model_.state) {
            case EquipmentState::Standby: state = {Text::st_standby, colors.text}; symbol = LV_SYMBOL_PAUSE; break;
            case EquipmentState::Transmitting: state = {Text::st_tx, colors.ok}; symbol = LV_SYMBOL_GPS; break;
            case EquipmentState::RfMuted: state = {Text::st_muted, colors.warning}; symbol = LV_SYMBOL_MUTE; break;
            case EquipmentState::Alarm: state = {Text::st_alarm, colors.danger}; symbol = LV_SYMBOL_BELL; break;
            case EquipmentState::Unknown: break;
        }
        lv_obj_t* banner = lv_obj_create(content_);
        lv_obj_set_size(banner, LV_PCT(100), 200);
        lv_obj_set_style_bg_color(banner, lv_color_hex(colors.surface), 0);
        lv_obj_set_style_border_color(banner, lv_color_hex(state.second), 0);
        lv_obj_set_style_border_width(banner, 3, 0);
        lv_obj_set_style_radius(banner, 10, 0);
        lv_obj_set_flex_flow(banner, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(banner, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(banner, 18, 0);
        lv_obj_remove_flag(banner, LV_OBJ_FLAG_SCROLLABLE);
        icon_of(banner, symbol, &lv_font_montserrat_32, state.second);
        label(banner, tr(as_int(state.first)), 2, state.second);
    }

    if (model_.mute != NetMute::None) {
        Text said = Text::mute_pending;
        std::uint32_t color = colors.warning;
        if (model_.mute == NetMute::Confirmed) {
            said = Text::mute_confirmed;
            color = colors.ok;
        } else if (model_.mute == NetMute::Unconfirmed) {
            said = Text::mute_unconfirmed;
            color = colors.danger;
        } else if (model_.mute == NetMute::Failed) {
            said = Text::mute_failed;
            color = colors.danger;
        }
        note(tr(as_int(said)), color);
    }
    if (model_.stop_failed && model_.mute != NetMute::Failed) {
        note(tr(as_int(Text::mute_failed)), colors.warning);
    }

    if (!readings) {
        server_page();  // says why there are no readings
        // it silences, it never starts anything; with readings on the page the one of the bar is enough
        lv_obj_t* mute = icon_button(content_, LV_SYMBOL_MUTE, tr(as_int(Text::mute_btn)), [this] { ask(Question::Mute); },
                                     colors.accent, colors.on_accent);
        lv_obj_set_size(mute, LV_PCT(100), 70);
        if (!model_.can_mute) {
            lv_obj_add_state(mute, LV_STATE_DISABLED);
        }
    } else if (status_all_) {
        icon_button(content_, LV_SYMBOL_LEFT, tr(as_int(Text::home_gauges)), [this] { show_status(false); }, colors.surface,
                    colors.text);
        build_tiles();
    } else {
        const auto strip = [this](int height) {
            lv_obj_t* object = row(content_);
            lv_obj_set_height(object, height);
            lv_obj_set_flex_flow(object, LV_FLEX_FLOW_ROW);
            lv_obj_set_style_pad_column(object, 8, 0);
            return object;
        };
        lv_obj_t* top = strip(214);
        for (std::size_t i = 0; i < kFmGauge; ++i) {
            gauge(top, i);
        }
        gauge(top, shows(Page::Fm) ? kFmGauge : kDabGauge);
        lv_obj_t* middle = strip(140);
        if (shows(Page::Fm)) {
            audio_meters(middle);
        }
        trend_card(middle);
        lv_obj_t* bottom = strip(108);
        reading_tile(bottom, "pa.reflected_power", Text::tile_ref);
        reading_tile(bottom, "supply.total_power", Text::tile_load);
        reading_tile(bottom, "frequency.carrier", Text::tile_carrier);
        lv_obj_t* all = icon_button(bottom, LV_SYMBOL_LIST, tr(as_int(Text::readings)), [this] { show_status(true); },
                                    colors.surface, colors.text);
        lv_obj_set_height(all, 108);
        lv_obj_set_flex_grow(all, 1);
    }
    note(tr(as_int(Text::no_transmit)), colors.muted);
}

// The switch that brings back what the mode leaves out. It is kept with the settings.
void Ui::all_pages_switch() {
    toggle(content_, tr(as_int(Text::menu_all)), model_.settings.menu_all, [this](bool on) {
        if (actions_.set_menu_all) {
            actions_.set_menu_all(on);
        }
    });
}

void Ui::alarm_link(lv_obj_t* parent, const AlarmRow& alarm) {
    const std::optional<Page> found = alarm_page(alarm.code, alarm.source);
    if (!found) {
        return;
    }
    const Palette& colors = theme(model_.settings.theme);
    const Page page = *found;
    if (!factory_has(model_.profile.get(), page)) {
        return;  // there is nothing to open on this equipment
    }
    const Text name = page == Page::Rds          ? Text::nav_rds
                      : page == Page::Dab        ? Text::nav_dab
                      : page == Page::Fm         ? Text::nav_fm
                      : page == Page::Power      ? Text::nav_pa
                                                 : Text::nav_tx;
    lv_obj_t* open = icon_button(parent, LV_SYMBOL_RIGHT, tr(as_int(name)), [this, page] { show(page); }, colors.surface,
                                 colors.text);
    lv_obj_set_style_pad_ver(open, 6, 0);
}

// The buttons of one group, as large tiles.
void Ui::build_group(Page group) {
    const Palette& colors = theme(model_.settings.theme);
    struct Face {
        Page page;
        Text name;
        const char* symbol;
    };
    static constexpr Face kFaces[] = {
        {Page::Transmitter, Text::nav_tx, LV_SYMBOL_GPS},
        {Page::Power, Text::nav_pa, LV_SYMBOL_CHARGE},
        {Page::History, Text::hi_title, LV_SYMBOL_IMAGE},
        {Page::Config, Text::nav_config, LV_SYMBOL_EDIT},
        {Page::Network, Text::nav_network, LV_SYMBOL_WIFI},
        {Page::System, Text::nav_system, LV_SYMBOL_DRIVE},
        {Page::Update, Text::nav_update, LV_SYMBOL_DOWNLOAD},
        {Page::Settings, Text::nav_settings, LV_SYMBOL_SETTINGS},
        {Page::Setup, Text::setup_title, LV_SYMBOL_OK},
        {Page::About, Text::nav_about, LV_SYMBOL_LIST},
    };
    lv_obj_set_style_pad_all(content_, 10, 0);
    lv_obj_t* grid = row(content_);
    lv_obj_set_style_pad_column(grid, 12, 0);
    lv_obj_set_style_pad_row(grid, 12, 0);
    for (const Face& face : kFaces) {
        const MenuEntry* entry = entry_of(face.page);
        if (entry == nullptr || entry->parent != group || offer(face.page) == Offer::Hidden) {
            continue;
        }
        const Page page = face.page;
        lv_obj_t* item = lv_button_create(grid);
        lv_obj_set_size(item, 207, 150);
        lv_obj_set_style_bg_color(item, lv_color_hex(colors.surface), 0);
        lv_obj_set_style_shadow_width(item, 0, 0);
        lv_obj_set_style_radius(item, 14, 0);
        lv_obj_set_style_border_width(item, 2, 0);
        lv_obj_set_style_border_color(item, lv_color_hex(colors.border), 0);
        lv_obj_set_style_pad_all(item, 6, 0);
        lv_obj_set_style_pad_row(item, 14, 0);
        lv_obj_set_flex_flow(item, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(item, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(item, LV_OBJ_FLAG_SCROLLABLE);
        if (offer(face.page) == Offer::Unavailable) {
            lv_obj_add_state(item, LV_STATE_DISABLED);
            lv_obj_set_style_opa(item, LV_OPA_50, 0);
        }
        icon_of(item, face.symbol, &lv_font_montserrat_32, colors.accent);
        lv_obj_t* words = label(item, tr(as_int(face.name)), 0, colors.text);
        lv_label_set_long_mode(words, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(words, LV_PCT(100));
        lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
        bind(item, LV_EVENT_CLICKED, [this, page](lv_obj_t*) { show(page); });
    }
}

// The path of the signal, each block a button to its page. The lamps and the lines of the RF side follow the state of
// the equipment; without fresh data they are grey.
void Ui::build_signal() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_set_style_pad_all(content_, 10, 0);
    lv_obj_set_style_pad_row(content_, 8, 0);
    const Offer fm_offer = offer(Page::Fm);
    const Offer rds_offer = offer(Page::Rds);
    const Offer dab_offer = offer(Page::Dab);
    const bool fm = fm_offer != Offer::Hidden;
    const bool dab = dab_offer != Offer::Hidden;
    // FM and DAB together have an amplifier and an output each; alone, one
    const bool both = fm_offer == Offer::Shown && dab_offer == Offer::Shown;
    const bool known = model_.linked && model_.state != EquipmentState::Unknown;
    std::uint32_t tone = colors.border;
    if (known) {
        tone = model_.state == EquipmentState::Transmitting ? colors.ok
               : model_.state == EquipmentState::Alarm      ? colors.danger
               : model_.state == EquipmentState::RfMuted    ? colors.warning
                                                            : colors.text;
    }
    lv_obj_t* board = lv_obj_create(content_);
    lv_obj_remove_style_all(board);
    lv_obj_set_size(board, 864, 420);
    lv_obj_remove_flag(board, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(board, LV_OBJ_FLAG_CLICKABLE);

    // the lines keep a pointer to their points
    static const lv_point_precise_t kTopIn[] = {{148, 90}, {179, 90}};
    static const lv_point_precise_t kTopJoin[] = {{327, 90}, {343, 90}, {343, 195}, {358, 195}};
    static const lv_point_precise_t kLowIn[] = {{148, 320}, {179, 320}};
    static const lv_point_precise_t kLowJoin[] = {{327, 320}, {343, 320}, {343, 225}, {358, 225}};
    // without the multiplex the stations and inputs go straight to the transmitter
    static const lv_point_precise_t kStraight[] = {{148, 320}, {343, 320}, {343, 225}, {358, 225}};
    static const lv_point_precise_t kUnder[] = {{148, 320}, {163, 320}, {163, 416}, {343, 416}, {343, 225}, {358, 225}};
    static const lv_point_precise_t kToPower[] = {{506, 210}, {537, 210}};
    static const lv_point_precise_t kToAir[] = {{685, 210}, {716, 210}};
    const auto wire = [board](const lv_point_precise_t* points, std::uint32_t count, std::uint32_t color) {
        lv_obj_t* line = lv_line_create(board);
        lv_line_set_points(line, points, count);
        lv_obj_set_style_line_width(line, 6, 0);
        lv_obj_set_style_line_color(line, lv_color_hex(color), 0);
        lv_obj_set_style_line_rounded(line, true, 0);
    };
    const std::uint32_t air = model_.state == EquipmentState::Transmitting && known ? colors.ok : colors.border;
    if (fm_offer == Offer::Shown) {
        wire(kTopIn, 2, colors.border);
        wire(kTopJoin, 4, air);
    }
    if (dab_offer == Offer::Shown) {
        wire(kLowIn, 2, colors.border);
        wire(kLowJoin, 4, air);
    } else if (dab_offer == Offer::Unavailable) {
        wire(kUnder, 6, air);
    } else {
        wire(kStraight, 4, air);
    }
    if (both) {
        static const lv_point_precise_t kFmPower[] = {{506, 180}, {521, 180}, {521, 90}, {537, 90}};
        static const lv_point_precise_t kDabPower[] = {{506, 240}, {521, 240}, {521, 320}, {537, 320}};
        static const lv_point_precise_t kFmAir[] = {{685, 90}, {716, 90}};
        static const lv_point_precise_t kDabAir[] = {{685, 320}, {716, 320}};
        wire(kFmPower, 4, air);
        wire(kDabPower, 4, air);
        wire(kFmAir, 2, air);
        wire(kDabAir, 2, air);
    } else {
        wire(kToPower, 2, air);
        wire(kToAir, 2, air);
    }

    const auto block = [this, board, &colors](int x, int y, const char* symbol, const std::string& name, std::uint32_t lamp,
                                              std::function<std::string()> figure, std::function<void()> open,
                                              Offer offered = Offer::Shown, const lv_image_dsc_t* picture = nullptr) {
        lv_obj_t* item = lv_button_create(board);
        lv_obj_set_pos(item, x, y);
        lv_obj_set_size(item, 148, 180);
        lv_obj_set_style_bg_color(item, lv_color_hex(colors.surface), 0);
        lv_obj_set_style_shadow_width(item, 0, 0);
        lv_obj_set_style_radius(item, 14, 0);
        lv_obj_set_style_border_width(item, 3, 0);
        lv_obj_set_style_border_color(item, lv_color_hex(lamp), 0);
        lv_obj_set_style_pad_all(item, 0, 0);
        lv_obj_remove_flag(item, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t* dot = lv_obj_create(item);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 14, 14);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(lamp), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_align(dot, LV_ALIGN_TOP_RIGHT, -8, 8);
        if (picture != nullptr) {
            lv_obj_t* image = lv_image_create(item);
            lv_image_set_src(image, picture);
            lv_obj_align(image, LV_ALIGN_TOP_MID, 0, 4);
        } else {
            lv_obj_align(icon_of(item, symbol, &lv_font_montserrat_32, colors.accent), LV_ALIGN_TOP_MID, 0, 16);
        }
        lv_obj_t* words = label(item, name.c_str(), 0, colors.text);
        lv_label_set_long_mode(words, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(words, 136);
        lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(words, LV_ALIGN_TOP_MID, 0, 62);
        lv_obj_t* value = label(item, "", 0, colors.muted);
        lv_obj_set_style_text_font(value, &synwave_font_latin_s, 0);
        lv_label_set_long_mode(value, LV_LABEL_LONG_DOT);
        lv_obj_set_size(value, 136, lv_font_get_line_height(&synwave_font_latin_s));
        lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(value, LV_ALIGN_BOTTOM_MID, 0, -8);
        if (offered == Offer::Unavailable) {
            lv_obj_add_state(item, LV_STATE_DISABLED);
            lv_obj_set_style_opa(item, LV_OPA_50, 0);
            lv_obj_set_style_border_color(item, lv_color_hex(colors.border), 0);
            return;
        }
        live(value, [figure = std::move(figure), &colors] { return std::make_pair(figure(), colors.muted); });
        bind(item, LV_EVENT_CLICKED, [open = std::move(open)](lv_obj_t*) { open(); });
    };
    // the figure of one quantity, empty when nobody reports it
    const auto reading = [this](const char* id) {
        return [this, id]() -> std::string {
            if (!model_.detail.valid) {
                return "-";
            }
            const auto found = readings_of(model_.detail, id);
            return found.empty() || found.front()->value.empty() || found.front()->quality != "VALID" ? std::string("-")
                                                                                                     : found.front()->value;
        };
    };
    const auto nothing = [] { return std::string(); };
    const auto name_of = [this](Text id) { return std::string(tr(as_int(id))); };
    // the carriers in use of each band, once the server has said which outputs there are
    const auto carriers = [this](bool band_fm) {
        int count = 0;
        for (const OutputItem& item : model_.detail.outputs) {
            count += item.fm == band_fm && item.enabled ? 1 : 0;
        }
        return count;
    };
    if (fm) {
        block(0, 0, LV_SYMBOL_AUDIO, name_of(Text::sg_audio), colors.border, reading("fm.audio_level_left"), [this] { show_fm(1); }, fm_offer);
        // the stereo coder with its RDS, and RDS2 named when its carriers are on
        const bool rds = rds_offer != Offer::Hidden;
        const std::string coder = !rds ? "MUX Stereo" : (model_.detail.rds2_on ? "MUX Stereo + RDS/RDS2" : "MUX Stereo + RDS");
        block(179, 0, LV_SYMBOL_KEYBOARD, coder, colors.border, nothing, [this, rds] {
            if (rds) {
                show(Page::Rds);
            } else {
                show_fm(0);
            }
        }, rds ? rds_offer : fm_offer, rds ? logo::rds() : nullptr);
    }
    block(0, 230, LV_SYMBOL_VOLUME_MAX, name_of(Text::nav_stations), colors.border, nothing, [this] { show_stations(false); });
    if (dab) {
        block(179, 230, LV_SYMBOL_LIST, name_of(Text::sg_mux), colors.border, reading("dab.capacity_used"), [this] { show_dab(0); }, dab_offer);
    }
    // the modulator: which bands it makes and how many carriers of each
    const bool made_fm = fm_offer == Offer::Shown;
    const bool made_dab = dab_offer == Offer::Shown;
    block(358, 120, LV_SYMBOL_GPS, name_of(Text::sg_mod), tone, [carriers, made_fm, made_dab] {
        std::string said;
        if (made_fm) {
            said = carriers(true) > 0 ? "FM " + std::to_string(carriers(true)) : "FM";
        }
        if (made_dab) {
            said += said.empty() ? "" : " + ";
            said += carriers(false) > 0 ? "DAB " + std::to_string(carriers(false)) : "DAB";
        }
        return said;
    }, [this] { show(Page::Transmitter); });
    if (both) {
        // a reading belongs to an amplifier only when the server says of which band it is
        const auto of_band = [this](const char* id, const char* band) {
            return [this, id, band]() -> std::string {
                if (model_.detail.valid) {
                    for (const auto* found : readings_of(model_.detail, id)) {
                        if (found->instance.find(band) != std::string::npos && !found->value.empty() && found->quality == "VALID") {
                            return found->value;
                        }
                    }
                }
                return "-";
            };
        };
        block(537, 0, LV_SYMBOL_CHARGE, name_of(Text::sg_pa) + " FM", tone, of_band("pa.forward_power", "fm"), [this] { show_power(0); });
        block(716, 0, LV_SYMBOL_SHUFFLE, name_of(Text::nav_outputs) + " FM", tone, of_band("pa.vswr", "fm"), [this] { show(Page::Outputs); });
        block(537, 230, LV_SYMBOL_CHARGE, name_of(Text::sg_pa) + " DAB", tone, of_band("pa.forward_power", "dab"), [this] { show_power(0); });
        block(716, 230, LV_SYMBOL_SHUFFLE, name_of(Text::nav_outputs) + " DAB", tone, of_band("pa.vswr", "dab"), [this] { show(Page::Outputs); });
    } else {
        block(537, 120, LV_SYMBOL_CHARGE, name_of(Text::sg_pa), tone, reading("pa.forward_power"), [this] { show_power(0); });
        block(716, 120, LV_SYMBOL_SHUFFLE, name_of(Text::nav_outputs), tone, reading("pa.vswr"), [this] { show(Page::Outputs); });
    }
    lv_obj_t* processing = button(board, tr(as_int(Text::nav_processor)), [this] { show(Page::Processor); }, colors.surface, colors.text);
    lv_obj_set_pos(processing, 358, 22);
    lv_obj_set_size(processing, 148, 74);
    lv_obj_set_style_border_width(processing, 3, 0);
    lv_obj_set_style_border_color(processing, lv_color_hex(colors.accent), 0);
    lv_obj_t* listening = button(board, tr(as_int(Text::nav_listen)), [this] { show(Page::Audio); }, colors.surface, colors.text);
    lv_obj_set_pos(listening, 358, 326);
    lv_obj_set_size(listening, 148, 74);
    lv_obj_set_style_border_width(listening, 3, 0);
    lv_obj_set_style_border_color(listening, lv_color_hex(colors.accent), 0);
    for (lv_obj_t* one : {processing, listening}) {
        lv_obj_set_style_pad_all(one, 6, 0);
        lv_obj_t* words = lv_obj_get_child(one, 0);
        lv_label_set_long_mode(words, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(words, 130);
        lv_obj_set_style_text_font(words, font_of_screen(0), 0);  // long names keep whole words
        lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
    }
    note(tr(as_int(Text::sg_hint)), colors.muted);
    if (fm_offer == Offer::Unavailable || rds_offer == Offer::Unavailable || dab_offer == Offer::Unavailable) {
        note(tr(as_int(Text::fac_none)), colors.warning);
    }
    all_pages_switch();
}

void Ui::build_about() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_set_style_pad_all(content_, 16, 0);
    lv_obj_set_style_pad_row(content_, 12, 0);
    lv_obj_t* head = panel(content_, LV_PCT(100), 152, colors);
    // the second logo, drawn for a white ground, as a badge
    const lv_image_dsc_t* badge = logo::image(logo::kAbout);
    if (badge != nullptr) {
        lv_obj_t* picture = lv_image_create(head);
        lv_image_set_src(picture, badge);
        lv_obj_set_style_radius(picture, 10, 0);
        lv_obj_align(picture, LV_ALIGN_LEFT_MID, 10, 0);
    }
    lv_obj_t* name = label(head, "SYNWAVE HMI", 2, colors.text);
    lv_obj_set_style_text_font(name, &synwave_font_latin_l, 0);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 330, -28);
    lv_obj_t* subtitle = label(head, tr(as_int(Text::subtitle)), 0, colors.muted);
    lv_obj_set_width(subtitle, 370);
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_WRAP);
    lv_obj_align(subtitle, LV_ALIGN_LEFT_MID, 332, 30);
    lv_obj_t* version = label(head, model_.version, 1, colors.text);
    lv_obj_set_style_text_font(version, &synwave_font_latin_m, 0);
    lv_obj_align(version, LV_ALIGN_RIGHT_MID, -24, 0);

    lv_obj_t* project = card(tr(as_int(Text::nav_about)), colors.border);
    line(project, tr(as_int(Text::version)), model_.version, colors.text);
    line(project, tr(as_int(Text::ab_license)), "GPL-3.0-or-later", colors.text);
    line(project, tr(as_int(Text::ab_author)), "JuanenRac (Electro Hobby 3D)", colors.text);
    label(project, tr(as_int(Text::ab_source)), 0, colors.muted);
    label(project, "github.com/JuanenRac/SYNWAVE-HMI", 0, colors.text);

    const Details& d = model_.detail;
    lv_obj_t* equipment = card(tr(as_int(Text::nav_config)), colors.border);
    line(equipment, tr(as_int(Text::about_board)), model_.board, colors.text);
    const FactoryProfile* made = model_.profile.get();
    const bool fm_made = factory_has(made, Page::Fm);
    const bool dab_made = factory_has(made, Page::Dab);
    line(equipment, tr(as_int(Text::fac_purpose)), fm_made && dab_made ? "FM + DAB" : (fm_made ? "FM" : (dab_made ? "DAB" : "-")),
         colors.text);
    // every line says something: without a value, a dash and why
    const auto without = [this](Text why) { return std::string("-  (") + tr(as_int(why)) + ")"; };
    const bool answered = model_.server_set && d.valid;
    const Text silent = Text::no_answer;
    std::string power = made != nullptr && !made->power_model.id.empty() ? made->power_model.id
                        : without(answered ? Text::fac_unset : silent);
    if (made != nullptr && !made->dac_module.empty()) {
        power += "  (DAC " + made->dac_module + ")";
    }
    line(equipment, tr(as_int(Text::fac_model)), power, colors.text);
    line(equipment, tr(as_int(Text::data_source)),
         tr(as_int(model_.settings.source == Source::Usb ? Text::src_usb : Text::src_net)), colors.text);
    const std::string server = model_.settings.source == Source::Usb
                                   ? std::string("SYNWAVE-SERVER (USB)")
                                   : (model_.settings.server_url.empty() ? without(Text::why_no_server) : model_.settings.server_url);
    line(equipment, tr(as_int(Text::nav_server)), server, colors.text);
    line(equipment, tr(as_int(Text::server_version)),
         answered && !d.server_version.empty() ? d.server_version : without(answered ? Text::not_reported : silent), colors.text);
    line(equipment, tr(as_int(Text::health)), answered && !d.health.empty() ? d.health : without(answered ? Text::not_reported : silent),
         colors.text);
    line(equipment, tr(as_int(Text::uptime)), shown_uptime(model_.uptime_s), colors.text);

    lv_obj_t* pair = row(content_);
    lv_obj_set_flex_flow(pair, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pair, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    for (lv_obj_t* half : {project, equipment}) {
        lv_obj_set_parent(half, pair);
        lv_obj_set_flex_grow(half, 1);
    }
}

}  // namespace synwave::hmi
