// =============================================================================
// SYNWAVE - main/ui_phone.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The page of the paired phones, over the page of the settings: the switch of this screen, the QR of a pairing window
// and the paired phones, each of which can be removed with two touches.
#include <string>

#include <cstdint>
#include "phone_text.hpp"
#include "themes.hpp"
#include "ui.hpp"

namespace synwave::hmi {

namespace {
constexpr int kWide = 1024;
constexpr int kHigh = 600;
constexpr int kTop = 56;  // the bar on top stays uncovered: stop and mute are never out of reach
}

std::string Ui::phone_key() const {
    const PhoneView& phone = model_.phone;
    std::string key = std::to_string(phone.enabled) + std::to_string(phone.offered) + std::to_string(phone.control) + phone.url +
                      std::to_string(phone.open) + phone.note + model_.wifi_address + phone_remove_;
    for (const PairedPhone& one : phone.phones) {
        key += one.id + std::to_string(one.connected);
    }
    return key;
}

void Ui::phone_window() {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    const int language = model_.settings.language;
    const PhoneView& phone = model_.phone;
    phone_shown_ = phone_key();
    dialog_ = lv_obj_create(lv_screen_active());
    lv_obj_set_size(dialog_, kWide, kHigh - kTop);
    lv_obj_set_pos(dialog_, 0, kTop);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_style_pad_all(dialog_, 16, 0);
    lv_obj_set_style_pad_row(dialog_, 12, 0);
    lv_obj_set_flex_flow(dialog_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(dialog_, LV_DIR_VER);

    const auto words = [this, language](lv_obj_t* parent, PhoneText word, std::uint32_t color, int size) {
        lv_obj_t* object = label(parent, phone_text(word, language), size, color);
        lv_label_set_long_mode(object, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(object, LV_PCT(100));
        return object;
    };
    lv_obj_t* head = row(dialog_);
    label(head, phone_text(PhoneText::title, language), 1, colors.text);
    sign(button(head, phone_text(PhoneText::close, language),
           [this] {
               if (model_.phone.open && actions_.phone_window) {
                   actions_.phone_window(false);
               }
               phone_remove_.clear();
               close_dialog();
           },
           colors.border, 0xFFFFFF), LV_SYMBOL_CLOSE, true);
    toggle(dialog_, phone_text(PhoneText::access, language), phone.enabled, [this](bool on) {
        if (actions_.phone_access) {
            actions_.phone_access(on);
        }
        model_.phone.enabled = on;
        phone_window();
    });
    if (!phone.note.empty()) {
        words(dialog_, phone.note == "full" ? PhoneText::full : PhoneText::not_saved, colors.danger, 1);
    }
    if (!phone.control) {
        words(dialog_, PhoneText::view_only, colors.warning, 0);
    }
    if (phone.enabled && model_.wifi_address.empty()) {
        words(dialog_, PhoneText::no_wifi, colors.warning, 1);
    } else if (phone.enabled && phone.open && !phone.url.empty()) {
        lv_obj_t* line = row(dialog_);
        lv_obj_t* code = lv_qrcode_create(line);
        lv_qrcode_set_size(code, 260);
        lv_qrcode_set_dark_color(code, lv_color_black());
        lv_qrcode_set_light_color(code, lv_color_white());
        lv_qrcode_update(code, phone.url.c_str(), static_cast<std::uint32_t>(phone.url.size()));
        // the quiet zone a reader needs, also on a dark theme
        lv_obj_set_style_border_color(code, lv_color_white(), 0);
        lv_obj_set_style_border_width(code, 12, 0);
        lv_obj_t* side = lv_obj_create(line);
        lv_obj_remove_style_all(side);
        lv_obj_set_size(side, 620, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(side, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(side, 12, 0);
        words(side, PhoneText::scan, colors.text, 1);
        phone_left_ = label(side, std::to_string(phone.left_s) + " s", 1, colors.accent);
        button(side, phone_text(PhoneText::stop, language),
               [this] {
                   if (actions_.phone_window) {
                       actions_.phone_window(false);
                   }
               },
               colors.border, 0xFFFFFF);
    } else if (phone.enabled && phone.offered) {
        button(dialog_, phone_text(PhoneText::pair, language),
               [this] {
                   if (actions_.phone_window) {
                       actions_.phone_window(true);
                   }
               },
               colors.accent, colors.on_accent);
    }
    if (phone.phones.empty()) {
        words(dialog_, PhoneText::none, colors.text, 0);
        return;
    }
    // the first touch arms the button, the second removes
    const auto remover = [this, language, &colors](lv_obj_t* parent, const std::string& id, PhoneText word) {
        const bool armed = phone_remove_ == id;
        button(parent, phone_text(armed ? PhoneText::again : word, language),
               [this, id] {
                   if (phone_remove_ == id) {
                       phone_remove_.clear();
                       if (actions_.phone_revoke) {
                           actions_.phone_revoke(id);
                       }
                   } else {
                       phone_remove_ = id;
                   }
                   phone_window();
               },
               armed ? colors.danger : colors.border, 0xFFFFFF);
    };
    for (const PairedPhone& one : phone.phones) {
        lv_obj_t* line = row(dialog_);
        lv_obj_t* name = label(line, one.name, 1, colors.text);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(name, 460);
        label(line, one.connected ? phone_text(PhoneText::connected, language) : "", 0, colors.ok);
        remover(line, one.id, PhoneText::remove);
    }
    remover(row(dialog_), "all", PhoneText::remove_all);
}

// Called with every new model: the page follows it, and the seconds of the window count down in place.
void Ui::phone_refresh() {
    if (dialog_ == nullptr || phone_shown_.empty()) {
        return;
    }
    if (phone_key() != phone_shown_) {
        phone_window();
    } else if (phone_left_ != nullptr) {
        lv_label_set_text(phone_left_, (std::to_string(model_.phone.left_s) + " s").c_str());
    }
}

}  // namespace synwave::hmi
