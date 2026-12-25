// =============================================================================
// SYNWAVE - main/meter_widget.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include "meter_widget.hpp"

#include <algorithm>
#include <cstdint>

#include "meter.hpp"

namespace synwave::hmi {

namespace {

constexpr std::uint32_t kStepMs = 33;  // about the refresh of the panel
constexpr std::uint32_t kFace = 0x050506;
constexpr std::uint32_t kGreen = 0x27C46B, kAmberColor = 0xFFB000, kRedColor = 0xFF2A3C;

struct State {
    meter::Ballistics motion;
    std::optional<float> peak, average;
    MeterSource source;
    std::uint32_t at = 0;
    lv_timer_t* timer = nullptr;
    int lit = -1, filled = -1, held = -1;  // what is drawn, so that the object is drawn again only when it moves
};

std::uint32_t zone_color(int segment) {
    const float start = meter::segment_start(segment);
    return start >= meter::kRed ? kRedColor : (start >= meter::kAmber ? kAmberColor : kGreen);
}

void draw(lv_event_t* event) {
    lv_obj_t* bar = static_cast<lv_obj_t*>(lv_event_get_target(event));
    const State* state = static_cast<const State*>(lv_event_get_user_data(event));
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(bar, &area);
    const int width = lv_area_get_width(&area) - 4;
    lv_draw_rect_dsc_t box;
    lv_draw_rect_dsc_init(&box);
    box.radius = 1;
    for (int i = 0; i < meter::kSegments; ++i) {
        lv_area_t segment;
        segment.x1 = area.x1 + 2 + width * i / meter::kSegments;
        segment.x2 = area.x1 + 2 + width * (i + 1) / meter::kSegments - 3;
        segment.y1 = area.y1 + 2;
        segment.y2 = area.y2 - 2;
        const bool present = state->motion.present;
        lv_opa_t opacity = 36;  // unlit, still showing its zone
        if (present && i < state->filled) {
            opacity = LV_OPA_COVER;  // up to the average
        } else if (present && i < state->lit) {
            opacity = 170;  // between the average and the peak
        } else if (present && state->held > 0 && i == state->held - 1) {
            opacity = LV_OPA_COVER;
        }
        box.bg_color = lv_color_hex(present ? zone_color(i) : 0x6B7077);
        box.bg_opa = opacity;
        lv_draw_rect(layer, &box, &segment);
    }
}

void step(lv_timer_t* timer) {
    lv_obj_t* bar = static_cast<lv_obj_t*>(lv_timer_get_user_data(timer));
    State* state = static_cast<State*>(lv_obj_get_user_data(bar));
    const std::uint32_t now = lv_tick_get();
    std::optional<float> peak = state->peak;
    std::optional<float> average = state->average;
    if (state->source) {
        std::optional<float> newer_peak, newer_average;
        if (state->source(newer_peak, newer_average)) {
            peak = newer_peak;
            average = newer_average;
        }
    }
    state->motion.step(peak, average, now - state->at);
    state->at = now;
    const bool present = state->motion.present;
    const int lit = present ? meter::segments_of(state->motion.peak) : 0;
    const int filled = present ? std::min(lit, meter::segments_of(state->motion.average)) : 0;
    const int held = present ? meter::segments_of(state->motion.hold) : -1;
    if (lit != state->lit || filled != state->filled || held != state->held) {
        state->lit = lit;
        state->filled = filled;
        state->held = held;
        lv_obj_invalidate(bar);
    }
}

void gone(lv_event_t* event) {
    State* state = static_cast<State*>(lv_event_get_user_data(event));
    lv_timer_delete(state->timer);
    delete state;
}

}  // namespace

lv_obj_t* meter_bar_create(lv_obj_t* parent, int width, int height) {
    lv_obj_t* bar = lv_obj_create(parent);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, width, height);
    lv_obj_set_style_bg_color(bar, lv_color_hex(kFace), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bar, 3, 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    State* state = new State();
    state->at = lv_tick_get();
    lv_obj_set_user_data(bar, state);
    state->timer = lv_timer_create(step, kStepMs, bar);
    lv_obj_add_event_cb(bar, draw, LV_EVENT_DRAW_MAIN_END, state);
    lv_obj_add_event_cb(bar, gone, LV_EVENT_DELETE, state);
    return bar;
}

void meter_bar_set(lv_obj_t* bar, const std::optional<float>& peak, const std::optional<float>& average) {
    State* state = static_cast<State*>(lv_obj_get_user_data(bar));
    state->peak = peak;
    state->average = average;
}

void meter_bar_source(lv_obj_t* bar, MeterSource source) {
    static_cast<State*>(lv_obj_get_user_data(bar))->source = std::move(source);
}

lv_obj_t* meter_scale_create(lv_obj_t* parent, int width, std::uint32_t color, const lv_font_t* font) {
    lv_obj_t* scale = lv_obj_create(parent);
    lv_obj_remove_style_all(scale);
    lv_obj_set_size(scale, width + 40, 24);
    lv_obj_remove_flag(scale, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(scale, LV_OBJ_FLAG_CLICKABLE);
    constexpr int kMarks[] = {-60, -48, -36, -24, -18, -12, -6, 0};
    for (const int mark : kMarks) {
        lv_obj_t* words = lv_label_create(scale);
        lv_obj_set_style_text_font(words, font, 0);
        lv_obj_set_style_text_color(words, lv_color_hex(color), 0);
        lv_label_set_text_fmt(words, "%d", mark);
        const int x = 20 + 2 + (width - 4) * (mark + 60) / 60;
        lv_obj_set_width(words, 40);
        lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(words, x - 20, 0);
    }
    return scale;
}

}  // namespace synwave::hmi
