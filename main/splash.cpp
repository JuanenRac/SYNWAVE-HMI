// =============================================================================
// SYNWAVE - main/splash.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// See splash.hpp. Everything it keeps is static: nothing of it lies on the stack of the caller.
#include "splash.hpp"

#include <cmath>
#include <cstdint>

#include "lvgl.h"
#include "screen_text.hpp"
#include "themes.hpp"
#include "ui.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_l);

namespace synwave::hmi {

namespace {

constexpr int kWidth = 1024;
constexpr int kHeight = 600;
constexpr int kWavePoints = 97;
constexpr int kWaveWidth = 768;
constexpr int kWaveHeight = 60;
constexpr std::uint32_t kWaveEveryMs = 50;
constexpr std::uint32_t kShownAtLeastMs = 2000;
constexpr std::uint32_t kFadeMs = 300;

struct Splash {
    lv_obj_t* root = nullptr;
    lv_obj_t* wave = nullptr;
    lv_obj_t* bar = nullptr;
    lv_obj_t* percent = nullptr;
    lv_obj_t* words = nullptr;
    lv_timer_t* timer = nullptr;
    lv_timer_t* closing = nullptr;
    std::uint32_t shown_at = 0;
    float phase = 0.0f;
    int language = 0;
    lv_point_precise_t points[kWavePoints] = {};  // the line keeps a pointer to them
};

Splash g_splash;

Text words_of(BootStep step) {
    switch (step) {
        case BootStep::Touch: return Text::boot_screen;
        case BootStep::Network: return Text::boot_network;
        case BootStep::Services: return Text::boot_services;
        case BootStep::Link: return Text::boot_link;
        case BootStep::Pages: return Text::boot_pages;
        case BootStep::Ready: break;
    }
    return Text::boot_ready;
}

// A carrier whose swing grows and shrinks along the line: what a modulated signal looks like.
void draw_wave() {
    for (int i = 0; i < kWavePoints; ++i) {
        const float at = static_cast<float>(i) / (kWavePoints - 1);
        const float envelope = std::sin(at * 3.14159265f);
        const float swing = std::sin(at * 34.0f - g_splash.phase) * (0.65f + 0.35f * std::sin(at * 9.0f + g_splash.phase / 3.0f));
        g_splash.points[i].x = static_cast<lv_value_precise_t>(kWaveWidth * i / (kWavePoints - 1));
        g_splash.points[i].y = static_cast<lv_value_precise_t>(kWaveHeight / 2 + envelope * swing * (kWaveHeight / 2 - 3));
    }
    lv_line_set_points(g_splash.wave, g_splash.points, kWavePoints);
}

void move(lv_timer_t*) {
    g_splash.phase += 0.55f;
    draw_wave();
}

void gone(lv_event_t*) {
    if (g_splash.timer != nullptr) {
        lv_timer_delete(g_splash.timer);
    }
    if (g_splash.closing != nullptr) {
        lv_timer_delete(g_splash.closing);
    }
    g_splash.timer = nullptr;
    g_splash.closing = nullptr;
    g_splash.root = nullptr;
}

void bare(lv_obj_t* object) {
    lv_obj_remove_style_all(object);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
}

lv_obj_t* words(lv_obj_t* parent, const char* value, const lv_font_t* font, std::uint32_t color) {
    lv_obj_t* object = lv_label_create(parent);
    lv_label_set_text(object, value);
    lv_obj_set_style_text_font(object, font, 0);
    lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
    return object;
}

// One ring of the radio waves on one side of the mast; they light one after the other.
void ring(lv_obj_t* parent, int radius, int from, int to, std::uint32_t color, std::uint32_t delay) {
    lv_obj_t* arc = lv_arc_create(parent);
    bare(arc);
    lv_obj_set_size(arc, radius * 2, radius * 2);
    lv_obj_set_pos(arc, kWidth / 2 - radius, 130 - radius);
    lv_arc_set_bg_angles(arc, static_cast<lv_value_precise_t>(from), static_cast<lv_value_precise_t>(to));
    lv_obj_set_style_arc_color(arc, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_20, LV_PART_MAIN);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, arc);
    lv_anim_set_exec_cb(&anim, [](void* object, std::int32_t value) {
        lv_obj_set_style_arc_opa(static_cast<lv_obj_t*>(object), static_cast<lv_opa_t>(value), LV_PART_MAIN);
    });
    lv_anim_set_values(&anim, LV_OPA_20, LV_OPA_COVER);
    lv_anim_set_duration(&anim, 450);
    lv_anim_set_playback_duration(&anim, 450);
    lv_anim_set_delay(&anim, delay);
    lv_anim_set_repeat_delay(&anim, 300);
    lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&anim);
}

}  // namespace

void splash_show(int language, int theme_index, const char* version) {
    if (g_splash.root != nullptr) {
        return;
    }
    const Palette& colors = theme(theme_index);
    g_splash.language = language;
    g_splash.phase = 0.0f;
    g_splash.shown_at = lv_tick_get();

    lv_obj_t* root = lv_obj_create(lv_layer_top());
    g_splash.root = root;
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, kWidth, kHeight);
    lv_obj_set_style_bg_color(root, lv_color_hex(colors.background), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);  // no touch reaches a page that is not finished
    lv_obj_add_event_cb(root, gone, LV_EVENT_DELETE, nullptr);

    ring(root, 46, 145, 215, colors.accent, 0);
    ring(root, 46, 325, 35, colors.accent, 0);
    ring(root, 78, 145, 215, colors.accent, 250);
    ring(root, 78, 325, 35, colors.accent, 250);
    ring(root, 110, 145, 215, colors.accent, 500);
    ring(root, 110, 325, 35, colors.accent, 500);
    lv_obj_t* source = lv_obj_create(root);
    bare(source);
    lv_obj_set_size(source, 26, 26);
    lv_obj_set_pos(source, kWidth / 2 - 13, 130 - 13);
    lv_obj_set_style_radius(source, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(source, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_bg_opa(source, LV_OPA_COVER, 0);

    lv_obj_t* brand = lv_obj_create(root);
    bare(brand);
    lv_obj_set_size(brand, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(brand, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(brand, 6, 0);
    lv_obj_set_style_text_letter_space(words(brand, "SYN", &synwave_font_latin_l, colors.text), 6, 0);
    lv_obj_set_style_text_letter_space(words(brand, "WAVE", &synwave_font_latin_l, colors.accent), 6, 0);
    lv_obj_align(brand, LV_ALIGN_TOP_MID, 0, 254);
    lv_obj_t* subtitle = words(root, text(Text::subtitle, language), screen_font(language, 0), colors.muted);
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 328);

    g_splash.wave = lv_line_create(root);
    lv_obj_set_size(g_splash.wave, kWaveWidth, kWaveHeight);
    lv_obj_set_pos(g_splash.wave, (kWidth - kWaveWidth) / 2, 376);
    lv_obj_set_style_line_width(g_splash.wave, 3, 0);
    lv_obj_set_style_line_rounded(g_splash.wave, true, 0);
    lv_obj_set_style_line_color(g_splash.wave, lv_color_hex(colors.accent), 0);
    draw_wave();

    g_splash.bar = lv_bar_create(root);
    lv_obj_set_size(g_splash.bar, 600, 16);
    lv_obj_set_pos(g_splash.bar, (kWidth - 600) / 2, 474);
    lv_bar_set_range(g_splash.bar, 0, 100);
    lv_obj_set_style_bg_color(g_splash.bar, lv_color_hex(colors.surface), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(g_splash.bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(g_splash.bar, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(g_splash.bar, lv_color_hex(colors.border), LV_PART_MAIN);
    lv_obj_set_style_bg_color(g_splash.bar, lv_color_hex(colors.accent), LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(g_splash.bar, 250, 0);

    g_splash.words = words(root, "", screen_font(language, 0), colors.text);
    lv_obj_align(g_splash.words, LV_ALIGN_TOP_MID, 0, 500);
    g_splash.percent = words(root, "", &synwave_font_latin_s, colors.muted);
    lv_obj_align(g_splash.percent, LV_ALIGN_TOP_LEFT, (kWidth + 600) / 2 + 14, 470);
    lv_obj_t* stated = words(root, version, &synwave_font_latin_s, colors.muted);
    lv_obj_align(stated, LV_ALIGN_BOTTOM_MID, 0, -18);

    g_splash.timer = lv_timer_create(move, kWaveEveryMs, nullptr);
    splash_step(BootStep::Touch);
}

void splash_step(BootStep step) {
    if (g_splash.root == nullptr) {
        return;
    }
    lv_bar_set_value(g_splash.bar, boot_percent(step), LV_ANIM_ON);
    lv_label_set_text_fmt(g_splash.percent, "%d %%", boot_percent(step));
    lv_label_set_text(g_splash.words, text(words_of(step), g_splash.language));
    lv_obj_align(g_splash.words, LV_ALIGN_TOP_MID, 0, 500);
    if (step != BootStep::Ready || g_splash.closing != nullptr) {
        return;
    }
    const std::uint32_t seen = lv_tick_elaps(g_splash.shown_at);
    const std::uint32_t wait = seen + 400 < kShownAtLeastMs ? kShownAtLeastMs - seen : 400;
    g_splash.closing = lv_timer_create(
        [](lv_timer_t* timer) {
            lv_timer_delete(timer);
            g_splash.closing = nullptr;
            lv_obj_fade_out(g_splash.root, kFadeMs, 0);
            lv_obj_delete_delayed(g_splash.root, kFadeMs + 30);
        },
        wait, nullptr);
}

void splash_close() {
    if (g_splash.root != nullptr) {
        lv_obj_delete(g_splash.root);
    }
}

}  // namespace synwave::hmi
