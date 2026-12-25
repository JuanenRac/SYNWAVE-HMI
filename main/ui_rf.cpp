// =============================================================================
// SYNWAVE - main/ui_rf.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The screens of the RF analyzer, in the analyzer tab of the FM and DAB pages: overview (with the tuner), spectrum
// mask, constellation, impulse response, transmitter identification and the limits that raise alarms. They show what
// the server passes on, marked when it is simulated. A change is sent only after its confirmation and only moves what
// is received and judged: nothing here reaches the transmitter.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "screen_text.hpp"
#include "themes.hpp"
#include "ui.hpp"

extern "C" {
LV_FONT_DECLARE(synwave_font_latin_s);
}

namespace synwave::hmi {

namespace {

constexpr int kChartHeight = 230;
constexpr int kConstellationSide = 320;  // pixels of the square picture
constexpr float kSymbolRange = 1.75f;    // of the mean symbol size, from the middle to an edge

int as_int(Text id) { return static_cast<int>(id); }

std::string figure(const std::optional<float>& value, const char* unit, int decimals) {
    if (!value) {
        return "-";
    }
    char text[32];
    std::snprintf(text, sizeof text, "%.*f %s", decimals, static_cast<double>(*value), unit);
    return text;
}

// A line chart in the colours of the theme, without dots.
lv_obj_t* plot(lv_obj_t* parent, const Palette& colors, std::size_t points, float low, float high) {
    lv_obj_t* chart = lv_chart_create(parent);
    lv_obj_set_size(chart, LV_PCT(100), kChartHeight);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, static_cast<std::int32_t>(low), static_cast<std::int32_t>(high));
    lv_chart_set_point_count(chart, static_cast<std::uint32_t>(points));
    lv_chart_set_div_line_count(chart, 7, 9);
    lv_obj_set_style_bg_color(chart, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_color(chart, lv_color_hex(colors.border), 0);
    lv_obj_set_style_line_color(chart, lv_color_hex(colors.border), LV_PART_MAIN);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    return chart;
}

void set_point(lv_obj_t* chart, lv_chart_series_t* series, std::uint32_t at, float value, float low) {
    lv_chart_set_value_by_id(chart, series, at,
                             std::isnan(value) ? LV_CHART_POINT_NONE : static_cast<std::int32_t>(std::lround(std::max(value, low))));
}

Text check_name(const std::string& id) {
    return id == "dab_mask"    ? Text::rf_chk_dab_mask
           : id == "fm_mask"   ? Text::rf_chk_fm_mask
           : id == "mer"       ? Text::rf_chk_mer
           : id == "echo"      ? Text::rf_outside
           : id == "deviation" ? Text::an_deviation
           : id == "pilot"     ? Text::an_pilot
           : id == "frequency" ? Text::an_offset
                               : Text::rf_tii;
}

Text part_name(const std::string& feature) {
    return feature == "dab_tii"                  ? Text::rf_tii
           : feature == "dab_constellation"      ? Text::rf_constellation
           : feature == "dab_impulse_response"   ? Text::rf_impulse
           : feature == "dab_mask_trace"         ? Text::rf_mask_curve
                                                 : Text::an_mask;
}

Text fault_name(const std::string& fault) {
    return fault == "none"                ? Text::rf_f_none
           : fault == "weak_signal"       ? Text::rf_f_weak
           : fault == "echo"              ? Text::rf_f_echo
           : fault == "spectral_regrowth" ? Text::rf_f_regrowth
           : fault == "frequency_error"   ? Text::an_offset
           : fault == "over_deviation"    ? Text::an_deviation
           : fault == "no_tii"            ? Text::rf_f_no_tii
                                          : Text::count;
}

Text state_name(const std::string& state) {
    return state == "off" ? Text::ed_off : state == "ok" ? Text::rf_s_ok : state == "exceeded" ? Text::rf_s_over : Text::rf_s_unknown;
}

// The checks of the FM page and of the DAB one; the frequency error is of both.
bool check_of(const std::string& id, bool dab) {
    if (id == "frequency") {
        return true;
    }
    const bool fm = id == "fm_mask" || id == "deviation" || id == "pilot";
    return fm != dab;
}

}  // namespace

// What of the analyzer the page is built from: figures and curves are written live and do not count.
std::string Ui::rf_key(const AnalyzerView& a, std::size_t part) {
    std::string key = std::to_string(part) + std::to_string(a.report.mask.present) + a.report.mask.status +
                      std::to_string(a.report.mask.level.size()) + std::to_string(a.report.impulse.level.size()) +
                      std::to_string(a.report.constellation.i.empty()) + std::to_string(static_cast<int>(a.report.tii.state)) +
                      std::to_string(a.report.tii.list.size()) + std::to_string(a.limits.loaded);
    for (const rf::Check& c : a.limits.checks) {
        key += c.id + c.state + std::to_string(c.enabled) + std::to_string(c.min.value_or(0)) + std::to_string(c.max.value_or(0)) +
               c.mask + std::to_string(c.simulated) + std::to_string(c.value.empty());
        for (const std::string& id : c.expected) {
            key += id;
        }
    }
    for (const rf::Feature& f : a.options.features) {
        key += f.name + std::to_string(f.on);
    }
    return key + std::to_string(a.options.simulation) + a.options.fault + std::to_string(a.options.faults.size());
}

void Ui::build_rf(bool dab) {
    const std::vector<Text> parts =
        dab ? std::vector<Text>{Text::rf_overview, Text::an_mask, Text::rf_constellation, Text::rf_impulse, Text::rf_tii, Text::rf_limits}
            : std::vector<Text>{Text::rf_overview, Text::an_mask, Text::rf_limits};
    if (rf_part_ >= parts.size()) {
        rf_part_ = 0;
    }
    wave_tabs(parts, rf_part_, [this](std::size_t part) { show_rf(part); });
    if (rf_part_ == 0) {
        build_analyzer(dab);
        build_calibration();
        build_tuner(dab);
        return;
    }
    if (rf_part_ == parts.size() - 1) {
        rf_limits(dab);
        return;
    }
    if (!rf_ready(dab)) {
        return;
    }
    switch (rf_part_) {
        case 1: rf_mask(dab); break;
        case 2: rf_constellation(); break;
        case 3: rf_impulse(); break;
        default: rf_transmitters(); break;
    }
}

// Whether there is a measurement to draw; otherwise the page says why not.
bool Ui::rf_ready(bool dab) {
    const Palette& colors = theme(model_.settings.theme);
    const AnalyzerView& a = model_.analyzer;
    if (!a.loaded || a.dab != dab) {
        note(tr(as_int(Text::an_no_answer)), colors.muted);
        return false;
    }
    if (!a.enabled) {
        note(tr(as_int(Text::an_none)), colors.muted);
        return false;
    }
    if (!a.has_reading) {
        note(std::string(tr(as_int(Text::an_no_answer))) + "  (" + a.link + ")", colors.warning);
        return false;
    }
    if (a.stale) {
        note(tr(as_int(Text::q_stale)), colors.warning);
    }
    if (a.status != "ok") {
        note(std::string(tr(as_int(Text::not_reported))) + (a.status.empty() ? "" : "  (" + a.status + ")"), colors.warning);
        return false;
    }
    return true;
}

// A card of the analyzer, marked when what it shows is simulated.
lv_obj_t* Ui::rf_card(Text title) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = card(tr(as_int(title)), colors.border);
    if (model_.analyzer.simulated) {
        label(box, tr(as_int(Text::tile_simulated)), 0, colors.warning);
    }
    return box;
}

void Ui::rf_legend(lv_obj_t* parent, std::uint32_t color, Text words) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* line = row(parent);
    lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
    lv_obj_t* mark = lv_obj_create(line);
    lv_obj_set_size(mark, 28, 4);
    lv_obj_set_style_border_width(mark, 0, 0);
    lv_obj_set_style_radius(mark, 2, 0);
    lv_obj_set_style_bg_color(mark, lv_color_hex(color), 0);
    lv_obj_t* text = label(line, tr(as_int(words)), 0, colors.muted);
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    lv_obj_set_flex_grow(text, 1);
}

void Ui::rf_mask(bool dab) {
    const Palette& colors = theme(model_.settings.theme);
    const rf::Mask& mask = model_.analyzer.report.mask;
    if (!mask.present) {
        note(tr(as_int(Text::rf_no_data)), colors.muted);
        return;
    }
    lv_obj_t* box = rf_card(dab ? Text::rf_chk_dab_mask : Text::rf_chk_fm_mask);
    const auto value = [this, box, &colors](Text name, std::function<std::pair<std::string, std::uint32_t>()> read) {
        line(box, tr(as_int(name)), "-", colors.text);
        live(lv_obj_get_child(lv_obj_get_child(box, -1), 1), std::move(read));
    };
    value(Text::an_mask_over, [this, &colors] {
        const int passed = model_.analyzer.report.mask.passed;
        return std::make_pair(std::string(passed < 0 ? "-" : tr(as_int(passed == 0 ? Text::yes : Text::word_no))),
                              passed == 0 ? colors.danger : (passed == 1 ? colors.ok : colors.muted));
    });
    value(Text::an_margin, [this, &colors] {
        return std::make_pair(figure(model_.analyzer.report.mask.margin_db, "dB", 1), colors.text);
    });
    if (dab) {
        value(Text::an_offset, [this, &colors] {
            return std::make_pair(figure(model_.analyzer.report.mask.offset_hz, "Hz", 0), colors.text);
        });
    }
    if (mask.level.empty()) {
        label(box, tr(as_int(Text::rf_no_data)), 0, colors.muted);
        return;
    }
    lv_obj_t* chart = plot(box, colors, mask.level.size(), mask.floor_db, 0);
    lv_chart_series_t* limit = lv_chart_add_series(chart, lv_color_hex(colors.warning), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_series_t* measured = lv_chart_add_series(chart, lv_color_hex(colors.accent), LV_CHART_AXIS_PRIMARY_Y);
    live_.push_back([this, chart, limit, measured] {
        const rf::Mask& now = model_.analyzer.report.mask;
        const std::uint32_t points = lv_chart_get_point_count(chart);
        for (std::uint32_t i = 0; i < points && i < now.level.size() && i < now.limit.size(); ++i) {
            set_point(chart, measured, i, now.level[i], now.floor_db);
            set_point(chart, limit, i, now.limit[i], now.floor_db);
        }
        lv_chart_refresh(chart);
    });
    live_.back()();
    char span[64];
    std::snprintf(span, sizeof span, "%.0f ... %.0f kHz   %.0f ... 0 dB", static_cast<double>(mask.first_hz) / 1000,
                  static_cast<double>(mask.last_hz) / 1000, static_cast<double>(mask.floor_db));
    lv_obj_set_style_text_font(label(box, span, 0, colors.muted), &synwave_font_latin_s, 0);
    rf_legend(box, colors.accent, Text::rf_measured);
    rf_legend(box, colors.warning, Text::rf_limit);
    label(box, tr(as_int(Text::an_levels)), 0, colors.muted);
}

void Ui::rf_constellation() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = rf_card(Text::rf_constellation);
    line(box, tr(as_int(Text::an_mer)), "-", colors.text);
    live(lv_obj_get_child(lv_obj_get_child(box, -1), 1), [this, &colors] {
        return std::make_pair(figure(model_.analyzer.report.mer_db, "dB", 1), colors.text);
    });
    if (model_.analyzer.report.constellation.i.empty()) {
        label(box, tr(as_int(Text::rf_no_data)), 0, colors.muted);
        return;
    }
    constellation_pixels_.assign(static_cast<std::size_t>(kConstellationSide) * kConstellationSide, 0);
    lv_obj_t* canvas = lv_canvas_create(box);
    lv_canvas_set_buffer(canvas, constellation_pixels_.data(), kConstellationSide, kConstellationSide, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_style_align(canvas, LV_ALIGN_CENTER, 0);
    lv_obj_set_style_border_width(canvas, 1, 0);
    lv_obj_set_style_border_color(canvas, lv_color_hex(colors.border), 0);
    live_.push_back([this, canvas, &colors] {
        const rf::Constellation& c = model_.analyzer.report.constellation;
        const auto shade = [](std::uint32_t rgb) {
            return static_cast<std::uint16_t>(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
        };
        std::vector<std::uint16_t>& pixels = constellation_pixels_;
        std::fill(pixels.begin(), pixels.end(), shade(colors.background));
        constexpr int kMiddle = kConstellationSide / 2;
        for (int at = 0; at < kConstellationSide; ++at) {
            pixels[static_cast<std::size_t>(kMiddle) * kConstellationSide + static_cast<std::size_t>(at)] = shade(colors.border);
            pixels[static_cast<std::size_t>(at) * kConstellationSide + kMiddle] = shade(colors.border);
        }
        const float scale = static_cast<float>(kMiddle) / (kSymbolRange * rf::kSymbolScale);
        for (std::size_t s = 0; s < c.i.size() && s < c.q.size(); ++s) {
            const int x = kMiddle + static_cast<int>(std::lround(static_cast<float>(c.i[s]) * scale));
            const int y = kMiddle - static_cast<int>(std::lround(static_cast<float>(c.q[s]) * scale));
            for (int dy = -1; dy <= 2; ++dy) {
                for (int dx = -1; dx <= 2; ++dx) {
                    if (x + dx >= 0 && x + dx < kConstellationSide && y + dy >= 0 && y + dy < kConstellationSide) {
                        pixels[static_cast<std::size_t>(y + dy) * kConstellationSide + static_cast<std::size_t>(x + dx)] = shade(colors.accent);
                    }
                }
            }
        }
        lv_obj_invalidate(canvas);
    });
    live_.back()();
    label(box, tr(as_int(Text::rf_symbols)), 0, colors.muted);
}

void Ui::rf_impulse() {
    const Palette& colors = theme(model_.settings.theme);
    const rf::Impulse& impulse = model_.analyzer.report.impulse;
    lv_obj_t* box = rf_card(Text::rf_impulse);
    if (!impulse.present) {
        label(box, tr(as_int(Text::rf_no_data)), 0, colors.muted);
        return;
    }
    const auto value = [this, box, &colors](Text name, std::function<std::string()> read) {
        line(box, tr(as_int(name)), "-", colors.text);
        live(lv_obj_get_child(lv_obj_get_child(box, -1), 1),
             [read = std::move(read), &colors] { return std::make_pair(read(), colors.text); });
    };
    value(Text::rf_guard, [this] { return figure(model_.analyzer.report.impulse.guard_us, "us", 0); });
    value(Text::rf_outside, [this] { return figure(model_.analyzer.report.impulse.outside_db, "dB", 1); });
    lv_obj_t* chart = plot(box, colors, impulse.level.size(), -60, 0);
    lv_chart_series_t* inside = lv_chart_add_series(chart, lv_color_hex(colors.accent), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_series_t* late = lv_chart_add_series(chart, lv_color_hex(colors.warning), LV_CHART_AXIS_PRIMARY_Y);
    live_.push_back([this, chart, inside, late] {
        const rf::Impulse& now = model_.analyzer.report.impulse;
        const std::uint32_t points = lv_chart_get_point_count(chart);
        const float none = std::numeric_limits<float>::quiet_NaN();
        for (std::uint32_t i = 0; i < points && i < now.level.size() && i < now.late.size(); ++i) {
            set_point(chart, inside, i, now.late[i] != 0 ? none : now.level[i], -60);
            set_point(chart, late, i, now.late[i] != 0 ? now.level[i] : none, -60);
        }
        lv_chart_refresh(chart);
    });
    live_.back()();
    char span[64];
    std::snprintf(span, sizeof span, "%.0f ... %.0f us   -60 ... 0 dB", static_cast<double>(impulse.first_us),
                  static_cast<double>(impulse.last_us));
    lv_obj_set_style_text_font(label(box, span, 0, colors.muted), &synwave_font_latin_s, 0);
    rf_legend(box, colors.accent, Text::rf_within_guard);
    rf_legend(box, colors.warning, Text::rf_beyond_guard);
}

void Ui::rf_transmitters() {
    const Palette& colors = theme(model_.settings.theme);
    const rf::Tii& tii = model_.analyzer.report.tii;
    lv_obj_t* box = rf_card(Text::rf_tii);
    if (tii.state != rf::TiiState::Read || tii.list.empty()) {
        const Text why = tii.state == rf::TiiState::Absent     ? Text::rf_no_data
                         : tii.state == rf::TiiState::TooShort ? Text::rf_tii_short
                                                               : Text::rf_tii_none;
        lv_obj_t* text = label(box, tr(as_int(why)), 0, colors.muted);
        lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(text, LV_PCT(100));
        return;
    }
    label(box, tr(as_int(Text::rf_tii_columns)), 0, colors.muted);
    for (std::size_t i = 0; i < tii.list.size(); ++i) {
        line(box, tii.list[i].id, "-", colors.text);
        lv_obj_t* holder = lv_obj_get_child(box, -1);
        lv_obj_set_style_text_font(lv_obj_get_child(holder, 0), &synwave_font_latin_s, 0);
        lv_obj_set_style_text_font(lv_obj_get_child(holder, 1), &synwave_font_latin_s, 0);
        live(lv_obj_get_child(holder, 1), [this, i, &colors] {
            const std::vector<rf::Transmitter>& now = model_.analyzer.report.tii.list;
            const std::string words = i < now.size() ? figure(now[i].level_db, "dB", 1) + "    " +
                                                           figure(now[i].delay_us, "us", 1)
                                                     : std::string("-");
            return std::make_pair(words, colors.text);
        });
    }
}

void Ui::rf_order(const char* path, const std::string& body) {
    if (body.empty()) {
        return;
    }
    pending_key_ = path;
    pending_literal_ = body;
    protect(Question::Analyzer);
}

// Which calibration profile turns the dBFS figures into dBm. Measuring one needs a reference signal and is done in Studio.
void Ui::build_calibration() {
    const Palette& colors = theme(model_.settings.theme);
    const CalibrationView& calibration = model_.calibration;
    if (!calibration.loaded) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::cal_title)), colors.border);
    const bool may = may_edit(Editing::Analyzer) && model_.tune_write != WritePhase::Sending;
    switch_row(box, tr(as_int(Text::cal_use)), calibration.enabled, may,
               [this](bool on) { rf_order(kCalibrationPath, calibration_enable_body(on)); });
    if (calibration.profiles.empty()) {
        label(box, tr(as_int(Text::cal_none)), 0, colors.muted);
        return;
    }
    lv_obj_t* choices = row(box);
    for (const std::string& name : calibration.profiles) {
        const bool here = name == calibration.profile;
        lv_obj_t* choice = edit_button(choices, name, may && !here,
                                       [this, name] { rf_order(kCalibrationPath, calibration_select_body(name)); }, here);
        data_text(lv_obj_get_child(choice, 0));
    }
}

// The EDI stream this computer receives, and what is passed on to the network. Data only: no radio is involved.
void Ui::build_reception() {
    const Palette& colors = theme(model_.settings.theme);
    const ReceptionView& rx = model_.reception;
    if (!rx.enabled) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::rx_title)), colors.border);
    if (rx.link != "ok") {
        label(box, tr(as_int(Text::rx_no_link)), 0, colors.warning);
        return;
    }
    const bool receiving = rx.status == "receiving";
    label(box, tr(as_int(receiving ? Text::rx_receiving : (rx.status == "silent" ? Text::rx_silent : Text::rx_waiting))), 0,
          receiving ? colors.ok : colors.warning);
    if (!rx.ensemble.empty()) {
        lv_obj_t* name = label(box, rx.ensemble, 0, colors.text);
        data_text(name);
    }
    if (model_.tune_write == WritePhase::Refused) {
        label(box, tr(as_int(Text::rf_refused)), 0, colors.danger);
    }
    edit_reason(Editing::ChainNetwork);
    const bool may = rx.control && may_edit(Editing::ChainNetwork) && model_.tune_write != WritePhase::Sending;
    const auto flip = [this, box, may](Text name, const char* key, bool on) {
        switch_row(box, tr(as_int(name)), on, may, [this, key](bool wanted) { rf_order(kReceptionSwitchPath, reception_body(key, wanted)); });
    };
    flip(Text::rx_multicast, "multicast", rx.multicast);
    flip(Text::rx_announce, "announce", rx.announce);
    flip(Text::rx_labels, "read_labels", rx.read_labels);
    flip(Text::rx_pcm, "format", rx.pcm);
    for (const ReceivedService& service : rx.services) {
        std::string name = service.label.empty() ? service.sid : service.label;
        if (!service.what.empty()) {
            name += "  " + service.what;
        }
        const std::string sid = service.sid;
        switch_row(box, name, service.selected, may,
                   [this, sid](bool wanted) { rf_order(kReceptionSwitchPath, reception_body("send", wanted, sid)); });
        data_text(lv_obj_get_child(lv_obj_get_child(box, -1), 0));
        if (!service.problem.empty()) {
            lv_obj_t* problem = label(box, service.problem, 0, colors.warning);
            data_text(problem);
        }
    }
}

void Ui::rf_limits(bool dab) {
    const Palette& colors = theme(model_.settings.theme);
    const AnalyzerView& a = model_.analyzer;
    if (!a.loaded || a.dab != dab || !a.enabled || !a.limits.loaded) {
        note(tr(as_int(a.loaded && !a.enabled ? Text::an_none : Text::an_no_answer)), colors.muted);
        return;
    }
    const bool may = may_edit(Editing::Analyzer) && model_.tune_write != WritePhase::Sending;
    note(tr(as_int(Text::rf_reception)), colors.muted);
    edit_reason(Editing::Analyzer);
    if (model_.tune_write == WritePhase::Done) {
        note(tr(as_int(Text::rf_accepted)), colors.ok);
    } else if (model_.tune_write == WritePhase::Refused) {
        note(tr(as_int(Text::rf_refused)), colors.danger);
    }
    for (const rf::Check& check : a.limits.checks) {
        if (check_of(check.id, dab)) {
            rf_check(check, may);
        }
    }
    rf_parts(dab, may);
}

void Ui::rf_check(const rf::Check& check, bool may) {
    const Palette& colors = theme(model_.settings.theme);
    const bool over = check.state == "exceeded";
    lv_obj_t* box = card(tr(as_int(check_name(check.id))), over ? colors.danger : colors.border);
    const std::uint32_t state = over ? colors.danger : (check.state == "ok" ? colors.ok : colors.muted);
    label(box, tr(as_int(state_name(check.state))), 1, state);
    if (!check.value.empty()) {
        line(box, tr(as_int(Text::rf_measured)), "-", colors.text);
        const std::string id = check.id;
        live(lv_obj_get_child(lv_obj_get_child(box, -1), 1), [this, id, &colors] {
            for (const rf::Check& now : model_.analyzer.limits.checks) {
                if (now.id == id && !now.value.empty()) {
                    return std::make_pair(now.value + (now.unit.empty() ? "" : " " + now.unit), colors.text);
                }
            }
            return std::make_pair(std::string("-"), colors.muted);
        });
        if (check.simulated) {
            label(box, tr(as_int(Text::tile_simulated)), 0, colors.warning);
        }
    }
    const std::string id = check.id;
    switch_row(box, tr(as_int(Text::rf_alarm)), check.enabled, may,
               [this, id](bool on) { rf_order(rf::kAlarmsPath, rf::enable_body(id, on)); });
    for (const bool lower : {true, false}) {
        const std::optional<double>& limit = lower ? check.min : check.max;
        if (!limit) {
            continue;
        }
        char text[48];
        std::snprintf(text, sizeof text, "%.0f %s", *limit, check.unit.c_str());
        lv_obj_t* holder = edit_row(box, tr(as_int(lower ? Text::rf_min : Text::rf_max)), text);
        for (const int direction : {-1, 1}) {
            const double next = rf::stepped(check, lower, direction);
            const std::string key = std::string(lower ? "min_" : "max_") + (check.unit == "dB" ? "db" : "hz");
            edit_button(holder, direction < 0 ? "-" : "+", may && next != *limit,
                        [this, id, key, next] { rf_order(rf::kAlarmsPath, rf::number_body(id, key, next)); });
        }
    }
    if (!check.mask.empty()) {
        lv_obj_t* masks = row(box);
        for (const char* mask : {"critical_area", "other_cases"}) {
            const bool here = check.mask == mask;
            const Text name = mask[0] == 'c' ? Text::rf_mask_critical : Text::rf_mask_other;
            edit_button(masks, tr(as_int(name)), may && !here,
                        [this, mask = std::string(mask)] { rf_order(rf::kAlarmsPath, rf::mask_body(mask)); }, here);
        }
    }
    if (id == "tii") {
        std::string expected;
        for (const std::string& item : check.expected) {
            expected += (expected.empty() ? "" : "  ") + item;
        }
        line(box, tr(as_int(Text::rf_expected)), expected.empty() ? "-" : expected, colors.text);
        const std::string body = rf::expected_body(model_.analyzer.report.tii.list);
        edit_button(row(box), tr(as_int(Text::rf_use_current)), may && !body.empty(),
                    [this, body] { rf_order(rf::kAlarmsPath, body); });
    }
}

// The parts of the report the analyzer can switch off, and the simulated faults of its synthetic signal.
void Ui::rf_parts(bool dab, bool may) {
    const Palette& colors = theme(model_.settings.theme);
    const rf::Options& options = model_.analyzer.options;
    const std::string prefix = dab ? "dab_" : "fm_";
    if (!options.features.empty()) {
        lv_obj_t* box = card(tr(as_int(Text::rf_parts)), colors.border);
        for (const rf::Feature& feature : options.features) {
            if (feature.name.compare(0, prefix.size(), prefix) != 0) {
                continue;
            }
            const std::string name = feature.name;
            switch_row(box, tr(as_int(part_name(name))), feature.on, may,
                       [this, name](bool on) { rf_order(rf::kOptionsPath, rf::feature_body(name, on)); });
        }
    }
    if (!options.simulation) {
        return;
    }
    lv_obj_t* box = card(tr(as_int(Text::rf_fault_title)), colors.border);
    label(box, tr(as_int(Text::tile_simulated)), 0, colors.warning);
    lv_obj_t* faults = row(box);
    for (const std::string& fault : options.faults) {
        const Text name = fault_name(fault);
        const bool here = options.fault == fault;
        edit_button(faults, name == Text::count ? fault : tr(as_int(name)), may && !here,
                    [this, fault] { rf_order(rf::kOptionsPath, rf::fault_body(fault)); }, here);
    }
}

}  // namespace synwave::hmi
