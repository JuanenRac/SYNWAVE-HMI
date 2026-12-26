// =============================================================================
// SYNWAVE - main/splash.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// See splash.hpp. Everything it keeps is static: nothing of it lies on the stack of the caller.
//
// The picture is the animated logo, drawn in layers (logo/logo_assets.h) whose movements follow the same periods, delays
// and easing as the drawing it was made from: flowing lines (15 s and 19 s), the three radio arcs (2.8 s, 0.9 s apart),
// the breathing glow (4.5 s), the pulse of the ring (3.5 s) and the shine over the name (3.6 s).
#include "splash.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "logo/logo_images.hpp"
#include "lvgl.h"
#include "screen_text.hpp"
#include "ui.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);

namespace synwave::hmi {

namespace {

constexpr int kWidth = 1024;
constexpr int kHeight = 600;
constexpr std::uint32_t kFrameMs = 50;
constexpr std::uint32_t kShownAtLeastMs = 3000;  // one whole round of the radio arcs
constexpr std::uint32_t kFadeMs = 300;
constexpr std::uint32_t kBackground = 0x040406;
constexpr int kBarWidth = 600;
constexpr int kBarTop = 500;
constexpr int kWordsTop = 522;
constexpr int kGlintWidth = 90;
constexpr int kArcs = 3;
// the point the radio arcs grow from
constexpr int kOriginX = 600;
constexpr int kOriginY = 164;
// the name, outside of which the shine is not seen
constexpr int kNameLeft = 98;
constexpr int kNameTop = 330;
constexpr int kNameWidth = 884;
constexpr int kNameHeight = 89;

struct Splash {
    lv_obj_t* root = nullptr;
    lv_obj_t* glow = nullptr;
    lv_obj_t* halo = nullptr;
    lv_obj_t* waves[2][2] = {};
    lv_obj_t* arcs[kArcs] = {};
    lv_obj_t* shine = nullptr;
    lv_obj_t* bar = nullptr;
    lv_obj_t* glint = nullptr;
    lv_obj_t* percent = nullptr;
    lv_obj_t* words = nullptr;
    lv_timer_t* timer = nullptr;
    lv_timer_t* closing = nullptr;
    std::uint32_t shown_at = 0;
    int glow_opa = -1;
    int halo_opa = -1;
    int language = 0;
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

// The y of a CSS cubic-bezier(x1, y1, x2, y2) at the time x (0 to 1).
float eased(float x, float x1, float y1, float x2, float y2) {
    const auto at = [](float t, float a, float b) {
        const float u = 1.0f - t;
        return 3.0f * u * u * t * a + 3.0f * u * t * t * b + t * t * t;
    };
    float low = 0.0f;
    float high = 1.0f;
    for (int i = 0; i < 16; ++i) {
        const float middle = (low + high) / 2.0f;
        (at(middle, x1, x2) < x ? low : high) = middle;
    }
    return at(low, y1, y2);
}

float phase(std::uint32_t now, std::uint32_t period) { return static_cast<float>(now % period) / static_cast<float>(period); }

// From `low` to `high` and back, each half eased in and out.
float breathe(float at, float low, float high) {
    const float half = at < 0.5f ? at * 2.0f : (1.0f - at) * 2.0f;
    return low + (high - low) * eased(half, 0.42f, 0.0f, 0.58f, 1.0f);
}

// Only a change that can be seen is drawn again: these two layers are large.
void pulse(lv_obj_t* object, int& last, float opacity) {
    if (object == nullptr) {
        return;
    }
    const int value = std::min(255, static_cast<int>(opacity * 255.0f) / 8 * 8 + 4);
    if (value != last) {
        last = value;
        lv_obj_set_style_image_opa(object, static_cast<lv_opa_t>(value), 0);
    }
}

// Two copies of one period side by side, moving left (-1) or right (+1) and swaying up or down by 3 pixels.
void flow(lv_obj_t* (&pair)[2], const logo::Asset& asset, float at, int direction) {
    if (pair[0] == nullptr || pair[1] == nullptr) {
        return;
    }
    const int moved = static_cast<int>(at * kWidth);
    const int left = direction < 0 ? -moved : moved - kWidth;
    const float sway = (at < 0.5f ? at : 1.0f - at) * 6.0f;
    const int top = asset.y + static_cast<int>(std::lround(static_cast<float>(direction) * sway));
    lv_obj_set_pos(pair[0], left, top);
    lv_obj_set_pos(pair[1], left + kWidth, top);
}

void arc(int index, std::uint32_t now) {
    lv_obj_t* object = g_splash.arcs[index];
    const std::uint32_t delay = 900u * static_cast<std::uint32_t>(index);
    if (object == nullptr || now < delay) {
        return;  // until its turn it stays where it is drawn
    }
    const float at = phase(now - delay, 2800);
    const float moved = eased(at, 0.16f, 1.0f, 0.3f, 1.0f);
    const float size = 0.96f + 0.13f * moved;
    const float x = -8.0f + 20.0f * moved;
    const float y = 4.0f - 10.4f * moved;
    float opacity = 0.0f;
    if (at < 0.15f) {
        opacity = 0.95f * eased(at / 0.15f, 0.16f, 1.0f, 0.3f, 1.0f);
    } else if (at < 0.85f) {
        opacity = 0.95f - 0.10f * eased((at - 0.15f) / 0.70f, 0.16f, 1.0f, 0.3f, 1.0f);
    } else {
        opacity = 0.85f * (1.0f - eased((at - 0.85f) / 0.15f, 0.16f, 1.0f, 0.3f, 1.0f));
    }
    const logo::Asset& asset = logo::kTable[logo::kArc1 + index];
    lv_image_set_scale(object, static_cast<std::uint32_t>(std::lround(size * LV_SCALE_NONE)));
    lv_obj_set_pos(object, asset.x + static_cast<int>(std::lround(size * x)), asset.y + static_cast<int>(std::lround(size * y)));
    lv_obj_set_style_image_opa(object, static_cast<lv_opa_t>(opacity * 255.0f), 0);
}

void animate(std::uint32_t now) {
    pulse(g_splash.glow, g_splash.glow_opa, breathe(phase(now, 4500), 0.70f, 0.95f));
    pulse(g_splash.halo, g_splash.halo_opa, breathe(phase(now, 3500), 0.35f, 1.0f));
    flow(g_splash.waves[0], logo::kTable[logo::kWave1], phase(now, 15000), -1);
    flow(g_splash.waves[1], logo::kTable[logo::kWave2], phase(now, 19000), 1);
    for (int i = 0; i < kArcs; ++i) {
        arc(i, now);
    }
    if (g_splash.shine != nullptr) {
        // the drawing moves its bar from -160 to 1320 units; the layer was drawn at 400
        const float units = -160.0f + 1480.0f * phase(now, 3600);
        const logo::Asset& asset = logo::kTable[logo::kShimmer];
        lv_obj_set_pos(g_splash.shine, asset.x + static_cast<int>((units - 400.0f) * 0.8f) - kNameLeft, asset.y - kNameTop);
    }
    lv_obj_set_x(g_splash.glint, static_cast<int>(phase(now, 1200) * (kBarWidth + kGlintWidth)) - kGlintWidth);
}

void move(lv_timer_t*) { animate(lv_tick_elaps(g_splash.shown_at)); }

void gone(lv_event_t*) {
    if (g_splash.timer != nullptr) {
        lv_timer_delete(g_splash.timer);
    }
    if (g_splash.closing != nullptr) {
        lv_timer_delete(g_splash.closing);
    }
    g_splash = Splash();
    // the layers go with the picture; the badge of About is kept
    for (int id = 0; id < logo::kAbout; ++id) {
        logo::release(static_cast<logo::Id>(id));
    }
}

void bare(lv_obj_t* object) {
    lv_obj_remove_style_all(object);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_CLICKABLE);
}

lv_obj_t* layer(lv_obj_t* parent, logo::Id id) {
    const lv_image_dsc_t* source = logo::image(id);
    if (source == nullptr) {
        return nullptr;
    }
    lv_obj_t* object = lv_image_create(parent);
    lv_image_set_src(object, source);
    lv_obj_set_pos(object, logo::kTable[id].x, logo::kTable[id].y);
    return object;
}

// A layer of one colour: only its shape is kept.
lv_obj_t* light(lv_obj_t* parent, logo::Id id, std::uint32_t color) {
    lv_obj_t* object = layer(parent, id);
    if (object != nullptr) {
        lv_obj_set_style_image_recolor(object, lv_color_hex(color), 0);
        lv_obj_set_style_image_recolor_opa(object, LV_OPA_COVER, 0);
    }
    return object;
}

lv_obj_t* words(lv_obj_t* parent, const char* value, const lv_font_t* font, std::uint32_t color) {
    lv_obj_t* object = lv_label_create(parent);
    lv_label_set_text(object, value);
    lv_obj_set_style_text_font(object, font, 0);
    lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
    return object;
}

// From the back to the front, in the order of the drawing.
void draw_logo(lv_obj_t* root) {
    layer(root, logo::kBase);
    g_splash.glow = light(root, logo::kGlow, 0xC50A1C);
    for (int family = 0; family < 2; ++family) {
        const logo::Id id = family == 0 ? logo::kWave1 : logo::kWave2;
        for (lv_obj_t*& copy : g_splash.waves[family]) {
            copy = layer(root, id);
        }
    }
    g_splash.halo = light(root, logo::kHalo, 0xFF2637);
    layer(root, logo::kMark);
    for (int i = 0; i < kArcs; ++i) {
        const auto id = static_cast<logo::Id>(logo::kArc1 + i);
        g_splash.arcs[i] = layer(root, id);
        if (g_splash.arcs[i] != nullptr) {
            lv_image_set_pivot(g_splash.arcs[i], kOriginX - logo::kTable[id].x, kOriginY - logo::kTable[id].y);
        }
    }
    layer(root, logo::kWord);
    lv_obj_t* name = lv_obj_create(root);
    bare(name);
    lv_obj_set_size(name, kNameWidth, kNameHeight);
    lv_obj_set_pos(name, kNameLeft, kNameTop);
    g_splash.shine = layer(name, logo::kShimmer);
}

}  // namespace

void splash_show(int language, const char* version) {
    if (g_splash.root != nullptr) {
        return;
    }
    g_splash.language = language;
    g_splash.shown_at = lv_tick_get();

    // the logo is drawn for a black ground: the splash looks the same with every theme
    lv_obj_t* root = lv_obj_create(lv_layer_top());
    g_splash.root = root;
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, kWidth, kHeight);
    lv_obj_set_style_bg_color(root, lv_color_hex(kBackground), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);  // no touch reaches a page that is not finished
    lv_obj_add_event_cb(root, gone, LV_EVENT_DELETE, nullptr);
    draw_logo(root);

    // the loading bar, under the logo, with a light that runs along it
    g_splash.bar = lv_bar_create(root);
    lv_obj_set_size(g_splash.bar, kBarWidth, 12);
    lv_obj_set_pos(g_splash.bar, (kWidth - kBarWidth) / 2, kBarTop);
    lv_bar_set_range(g_splash.bar, 0, 100);
    lv_obj_set_style_bg_color(g_splash.bar, lv_color_hex(0x2A0A10), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(g_splash.bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(g_splash.bar, lv_color_hex(0xE60017), LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(g_splash.bar, 250, 0);
    g_splash.glint = lv_obj_create(g_splash.bar);
    bare(g_splash.glint);
    lv_obj_set_size(g_splash.glint, kGlintWidth, 12);
    lv_obj_set_style_bg_color(g_splash.glint, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_grad_color(g_splash.glint, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_grad_dir(g_splash.glint, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_bg_main_opa(g_splash.glint, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_grad_opa(g_splash.glint, LV_OPA_60, 0);
    lv_obj_set_style_bg_opa(g_splash.glint, LV_OPA_COVER, 0);

    g_splash.words = words(root, "", screen_font(language, 0), 0xF2F4F7);
    lv_obj_align(g_splash.words, LV_ALIGN_TOP_MID, 0, kWordsTop);
    g_splash.percent = words(root, "", &synwave_font_latin_s, 0xB2BAC2);
    lv_obj_align(g_splash.percent, LV_ALIGN_TOP_LEFT, (kWidth + kBarWidth) / 2 + 14, kBarTop - 5);
    lv_obj_t* stated = words(root, version, &synwave_font_latin_s, 0x8F98A3);
    lv_obj_align(stated, LV_ALIGN_BOTTOM_MID, 0, -12);

    animate(0);
    g_splash.timer = lv_timer_create(move, kFrameMs, nullptr);
    splash_step(BootStep::Touch);
}

void splash_step(BootStep step) {
    if (g_splash.root == nullptr) {
        return;
    }
    lv_bar_set_value(g_splash.bar, boot_percent(step), LV_ANIM_ON);
    lv_label_set_text_fmt(g_splash.percent, "%d %%", boot_percent(step));
    lv_label_set_text(g_splash.words, text(words_of(step), g_splash.language));
    lv_obj_align(g_splash.words, LV_ALIGN_TOP_MID, 0, kWordsTop);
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
