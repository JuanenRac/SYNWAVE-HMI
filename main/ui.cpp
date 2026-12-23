// =============================================================================
// SYNWAVE - main/ui.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// See ui.hpp. Layout for 1024 x 600: a bar on top, the pages on the left and the page on the right.
#include "ui.hpp"

#include <utility>

#include "screen_text.hpp"
#include "themes.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);
LV_FONT_DECLARE(synwave_font_latin_l);
LV_FONT_DECLARE(synwave_font_ja_s);
LV_FONT_DECLARE(synwave_font_ja_m);
LV_FONT_DECLARE(synwave_font_ja_l);
LV_FONT_DECLARE(synwave_font_zh_s);
LV_FONT_DECLARE(synwave_font_zh_m);
LV_FONT_DECLARE(synwave_font_zh_l);
LV_FONT_DECLARE(synwave_font_names);

namespace synwave::hmi {

namespace {

constexpr int kBar = 56;
constexpr int kMenu = 180;
constexpr int BOARD_W = 1024;
constexpr int BOARD_H = 600;

int as_int(Text id) { return static_cast<int>(id); }

const lv_font_t* font_of(int language, int size) {
    const std::string lang = kLanguages[static_cast<std::size_t>(language)];
    if (lang == "ja") {
        return size == 0 ? &synwave_font_ja_s : (size == 1 ? &synwave_font_ja_m : &synwave_font_ja_l);
    }
    if (lang == "zh") {
        return size == 0 ? &synwave_font_zh_s : (size == 1 ? &synwave_font_zh_m : &synwave_font_zh_l);
    }
    return size == 0 ? &synwave_font_latin_s : (size == 1 ? &synwave_font_latin_m : &synwave_font_latin_l);
}

void plain(lv_obj_t* object) {
    lv_obj_set_style_bg_opa(object, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(object, 0, 0);
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_set_style_radius(object, 0, 0);
}

void free_handlers(std::vector<std::function<void(lv_obj_t*)>*>& handlers) {
    for (auto* handler : handlers) {
        delete handler;
    }
    handlers.clear();
}

}  // namespace

Ui::Ui(Model model, Actions actions) : model_(std::move(model)), actions_(std::move(actions)) {}

const char* Ui::tr(int id) const { return text(static_cast<Text>(id), model_.settings.language); }

void Ui::start() { rebuild(); }

void Ui::on_event(lv_event_t* event) {
    auto* handler = static_cast<std::function<void(lv_obj_t*)>*>(lv_event_get_user_data(event));
    // a copy: the handler may rebuild the page that owns it
    const std::function<void(lv_obj_t*)> call = *handler;
    call(static_cast<lv_obj_t*>(lv_event_get_target(event)));
}

void Ui::bind(lv_obj_t* object, lv_event_code_t code, std::function<void(lv_obj_t*)> handler) {
    auto* kept = new std::function<void(lv_obj_t*)>(std::move(handler));
    (building_fixed_ ? fixed_handlers_ : handlers_).push_back(kept);
    lv_obj_add_event_cb(object, &Ui::on_event, code, kept);
}

lv_obj_t* Ui::label(lv_obj_t* parent, const std::string& value, int size, std::uint32_t color) {
    lv_obj_t* object = lv_label_create(parent);
    lv_label_set_text(object, value.c_str());
    lv_obj_set_style_text_font(object, font_of(model_.settings.language, size), 0);
    lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
    return object;
}

lv_obj_t* Ui::button(lv_obj_t* parent, const std::string& value, std::function<void()> action, std::uint32_t fill,
                     std::uint32_t ink) {
    lv_obj_t* object = lv_button_create(parent);
    lv_obj_set_style_bg_color(object, lv_color_hex(fill), 0);
    lv_obj_set_style_shadow_width(object, 0, 0);
    lv_obj_set_style_radius(object, 6, 0);
    lv_obj_set_style_pad_hor(object, 18, 0);
    lv_obj_set_style_pad_ver(object, 12, 0);
    lv_obj_center(label(object, value, 1, ink));
    bind(object, LV_EVENT_CLICKED, [action = std::move(action)](lv_obj_t*) { action(); });
    return object;
}

lv_obj_t* Ui::row(lv_obj_t* parent) {
    lv_obj_t* object = lv_obj_create(parent);
    plain(object);
    lv_obj_set_size(object, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(object, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(object, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(object, 12, 0);
    lv_obj_set_style_pad_row(object, 10, 0);
    return object;
}

lv_obj_t* Ui::toggle(lv_obj_t* parent, const std::string& value, bool on, std::function<void(bool)> action) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* line = row(parent);
    lv_obj_t* sw = lv_switch_create(line);
    lv_obj_set_size(sw, 72, 36);
    lv_obj_set_style_bg_color(sw, lv_color_hex(colors.border), 0);
    lv_obj_set_style_bg_color(sw, lv_color_hex(colors.accent), static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | static_cast<lv_style_selector_t>(LV_STATE_CHECKED));
    if (on) {
        lv_obj_add_state(sw, LV_STATE_CHECKED);
    }
    bind(sw, LV_EVENT_VALUE_CHANGED,
         [action = std::move(action)](lv_obj_t* object) { action(lv_obj_has_state(object, LV_STATE_CHECKED)); });
    label(line, value, 1, colors.text);
    return sw;
}

lv_obj_t* Ui::field(lv_obj_t* parent, const std::string& value, bool secret, std::size_t limit) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* object = lv_textarea_create(parent);
    lv_textarea_set_one_line(object, true);
    lv_textarea_set_password_mode(object, secret);
    lv_textarea_set_max_length(object, static_cast<std::uint32_t>(limit));
    lv_textarea_set_text(object, value.c_str());
    lv_obj_set_width(object, 560);
    lv_obj_set_style_bg_color(object, lv_color_hex(colors.background), 0);
    lv_obj_set_style_text_color(object, lv_color_hex(colors.text), 0);
    lv_obj_set_style_border_color(object, lv_color_hex(colors.border), 0);
    lv_obj_set_style_text_font(object, &synwave_font_latin_m, 0);
    bind(object, LV_EVENT_CLICKED, [this](lv_obj_t* target) { keyboard_for(target); });
    return object;
}

void Ui::keyboard_for(lv_obj_t* textarea) {
    if (keyboard_ == nullptr) {
        keyboard_ = lv_keyboard_create(lv_screen_active());
        lv_obj_set_size(keyboard_, BOARD_W, 270);
        lv_obj_set_style_text_font(keyboard_, &lv_font_montserrat_24, 0);
        lv_obj_add_event_cb(
            keyboard_,
            [](lv_event_t* event) {
                Ui* ui = static_cast<Ui*>(lv_event_get_user_data(event));
                lv_obj_add_flag(ui->keyboard_, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_height(ui->content_, BOARD_H - kBar);
            },
            LV_EVENT_READY, this);
        lv_obj_add_event_cb(
            keyboard_,
            [](lv_event_t* event) {
                Ui* ui = static_cast<Ui*>(lv_event_get_user_data(event));
                lv_obj_add_flag(ui->keyboard_, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_height(ui->content_, BOARD_H - kBar);
            },
            LV_EVENT_CANCEL, this);
    }
    lv_keyboard_set_textarea(keyboard_, textarea);
    lv_obj_remove_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(keyboard_);
    lv_obj_set_height(content_, BOARD_H - kBar - 270);
    lv_obj_scroll_to_view_recursive(textarea, LV_ANIM_OFF);
}

void Ui::close_dialog() {
    if (dialog_ != nullptr) {
        lv_obj_delete_async(dialog_);
        dialog_ = nullptr;
    }
}

// The keypad covers the lower part, the fields the upper one.
void Ui::ask_code(bool define) {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    dialog_ = lv_obj_create(lv_screen_active());
    lv_obj_set_size(dialog_, BOARD_W, BOARD_H);
    lv_obj_set_pos(dialog_, 0, 0);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_style_pad_all(dialog_, 16, 0);
    lv_obj_remove_flag(dialog_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* keys = lv_keyboard_create(dialog_);
    lv_keyboard_set_mode(keys, LV_KEYBOARD_MODE_NUMBER);
    lv_obj_set_size(keys, 640, 270);
    lv_obj_align(keys, LV_ALIGN_BOTTOM_MID, 0, 0);

    const bool change = define && model_.code_set;
    const Text names[3] = {change ? Text::code_current : (define ? Text::code_new : Text::code_enter),
                           change ? Text::code_new : Text::code_repeat, Text::code_repeat};
    const int fields = define ? (change ? 3 : 2) : 1;
    for (int i = 0; i < 3; ++i) {
        code_fields_[i] = nullptr;
        if (i >= fields) {
            continue;
        }
        lv_obj_t* name = label(dialog_, tr(as_int(names[i])), 0, colors.text);
        lv_obj_set_pos(name, 40, 14 + i * 56);
        lv_obj_t* input = lv_textarea_create(dialog_);
        lv_textarea_set_one_line(input, true);
        lv_textarea_set_password_mode(input, true);
        lv_textarea_set_accepted_chars(input, "0123456789");
        lv_textarea_set_max_length(input, static_cast<std::uint32_t>(kMaxCode));
        lv_obj_set_size(input, 300, 48);
        lv_obj_set_pos(input, 440, 4 + i * 56);
        lv_obj_set_style_text_font(input, &synwave_font_latin_m, 0);
        bind(input, LV_EVENT_CLICKED, [keys](lv_obj_t* target) { lv_keyboard_set_textarea(keys, target); });
        code_fields_[i] = input;
    }
    lv_keyboard_set_textarea(keys, code_fields_[0]);
    bind(keys, LV_EVENT_READY, [this, define](lv_obj_t*) { submit_code(define); });
    bind(keys, LV_EVENT_CANCEL, [this](lv_obj_t*) { close_dialog(); });

    code_note_ = label(dialog_, "", 0, colors.danger);
    lv_obj_set_pos(code_note_, 40, 190);
    lv_obj_t* cancel = button(dialog_, tr(as_int(Text::cancel)), [this] { close_dialog(); }, colors.border, 0xFFFFFF);
    lv_obj_set_pos(cancel, 780, 10);
    lv_obj_t* accept = button(dialog_, tr(as_int(Text::yes)), [this, define] { submit_code(define); }, colors.accent,
                              colors.on_accent);
    lv_obj_set_pos(accept, 780, 90);
}

void Ui::submit_code(bool define) {
    const auto value = [this](int i) {
        return code_fields_[i] == nullptr ? std::string() : std::string(lv_textarea_get_text(code_fields_[i]));
    };
    CodeResult result = CodeResult::Invalid;
    if (define) {
        const bool change = code_fields_[2] != nullptr;
        const std::string next = value(change ? 1 : 0);
        if (next != value(change ? 2 : 1)) {
            lv_label_set_text(code_note_, tr(as_int(Text::code_mismatch)));
            return;
        }
        result = actions_.set_code ? actions_.set_code(change ? value(0) : std::string(), next) : CodeResult::Invalid;
    } else {
        result = actions_.check_code ? actions_.check_code(value(0)) : CodeResult::NotSet;
    }
    if (result == CodeResult::Ok) {
        if (define) {
            model_.code_set = true;
            close_dialog();
            key_.clear();
        } else {
            // the second confirmation
            ask(false);
        }
        return;
    }
    const Text why = result == CodeResult::Locked    ? Text::code_locked
                     : result == CodeResult::Invalid ? Text::code_shape
                     : result == CodeResult::NotSet  ? Text::code_none
                                                     : Text::code_wrong;
    lv_label_set_text(code_note_, tr(as_int(why)));
    for (lv_obj_t* input : code_fields_) {
        if (input != nullptr) {
            lv_textarea_set_text(input, "");
        }
    }
}

void Ui::ask(bool mute) {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    dialog_ = lv_obj_create(lv_screen_active());
    lv_obj_set_size(dialog_, 640, 260);
    lv_obj_center(dialog_);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_flex_flow(dialog_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(dialog_, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* question = label(dialog_, tr(as_int(mute ? Text::mute_question : Text::upd_question)), 1, colors.text);
    lv_label_set_long_mode(question, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(question, LV_PCT(95));
    lv_obj_set_style_text_align(question, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* buttons = row(dialog_);
    lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    button(buttons, tr(as_int(Text::cancel)), [this] { close_dialog(); }, colors.border, 0xFFFFFF);
    button(
        buttons, tr(as_int(Text::yes)),
        [this, mute] {
            close_dialog();
            if (mute) {
                actions_.mute();
            } else {
                actions_.install_update();
            }
        },
        colors.accent, colors.on_accent);
}

void Ui::show(Page page) {
    if (page_ == Page::Update && page != Page::Update && model_.update == UpdatePhase::Waiting && actions_.receive) {
        actions_.receive(false);
    }
    page_ = page;
    rebuild();
}

void Ui::rebuild() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* screen = lv_screen_active();
    lv_obj_clean(screen);
    keyboard_ = nullptr;
    dialog_ = nullptr;
    // on_event calls a copy, so the handler that asked for this can be freed now
    free_handlers(fixed_handlers_);
    free_handlers(handlers_);

    lv_obj_set_style_bg_color(screen, lv_color_hex(colors.background), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    building_fixed_ = true;

    lv_obj_t* bar = lv_obj_create(screen);
    plain(bar);
    lv_obj_set_size(bar, BOARD_W, kBar);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_width(bar, 3, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(colors.accent), 0);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* brand = label(bar, "SYNWAVE", 1, colors.text);
    lv_obj_set_style_text_font(brand, &synwave_font_latin_m, 0);
    lv_obj_set_style_text_letter_space(brand, 6, 0);
    lv_obj_align(brand, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t* sub = label(bar, tr(as_int(Text::subtitle)), 0, colors.muted);
    lv_obj_align(sub, LV_ALIGN_LEFT_MID, 220, 0);
    link_label_ = label(bar, "", 0, colors.muted);
    lv_obj_align(link_label_, LV_ALIGN_RIGHT_MID, -20, 0);

    lv_obj_t* menu = lv_obj_create(screen);
    plain(menu);
    lv_obj_set_pos(menu, 0, kBar);
    lv_obj_set_size(menu, kMenu, BOARD_H - kBar);
    lv_obj_set_style_pad_all(menu, 8, 0);
    lv_obj_set_style_pad_row(menu, 8, 0);
    lv_obj_set_flex_flow(menu, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(menu, LV_OBJ_FLAG_SCROLLABLE);
    const std::pair<Page, Text> pages[] = {{Page::Status, Text::nav_home},     {Page::Network, Text::nav_network},
                                           {Page::Server, Text::nav_server},   {Page::Settings, Text::nav_settings},
                                           {Page::Update, Text::nav_update},   {Page::About, Text::nav_about}};
    for (const auto& entry : pages) {
        const bool here = entry.first == page_;
        lv_obj_t* item = button(menu, tr(as_int(entry.second)), [this, page = entry.first] { show(page); },
                                here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
        lv_obj_set_size(item, LV_PCT(100), 78);
    }

    content_ = lv_obj_create(screen);
    plain(content_);
    lv_obj_set_pos(content_, kMenu, kBar);
    lv_obj_set_size(content_, BOARD_W - kMenu, BOARD_H - kBar);
    building_fixed_ = false;
    show_link();
    build_page();
}

void Ui::show_link() {
    const std::string source = tr(as_int(model_.settings.source == Source::Usb ? Text::src_usb : Text::src_net));
    lv_label_set_text(link_label_,
                      (source + ": " + tr(as_int(model_.linked ? Text::link_ok : Text::link_none))).c_str());
    lv_obj_align(link_label_, LV_ALIGN_RIGHT_MID, -20, 0);
}

std::string Ui::page_key() const {
    const Model& m = model_;
    std::string key = std::to_string(static_cast<int>(page_));
    const auto add = [&key](const std::string& part) { key += '|' + part; };
    switch (page_) {
        case Page::Status:
            add(std::to_string(static_cast<int>(m.state)) + std::to_string(static_cast<int>(m.mute)));
            add(std::to_string(m.linked) + std::to_string(m.can_mute) + std::to_string(static_cast<int>(m.settings.source)));
            break;
        case Page::Network:
            add(m.wifi_address);
            add(m.cable_text);
            add(m.settings.wifi_ssid);
            add(std::to_string(m.scanning));
            for (const Network& n : m.networks) {
                add(n.ssid);
            }
            break;
        case Page::Server:
            add(m.settings.server_url);
            add(std::to_string(m.token_saved) + std::to_string(m.settings.allow_plain_http) +
                std::to_string(static_cast<int>(m.settings.source)));
            break;
        case Page::Update:
            add(std::to_string(static_cast<int>(m.update)) + std::to_string(m.settings.update_github) +
                std::to_string(m.settings.update_package));
            add(m.update_version + m.update_reason + m.receive_code);
            add(std::to_string(m.update_percent));
            add(std::to_string(m.code_set) + std::to_string(m.state == EquipmentState::Transmitting));
            add(m.wifi_address);
            break;
        case Page::About:
            add(std::to_string(m.dropped_frames));
            break;
        case Page::Settings:
            break;
    }
    return key;
}

void Ui::update(const Model& model) {
    const bool redraw = model.settings.language != model_.settings.language || model.settings.theme != model_.settings.theme;
    model_ = model;
    if (redraw) {
        rebuild();
        return;
    }
    show_link();
    // never under a person who is typing
    const bool typing = keyboard_ != nullptr && !lv_obj_has_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
    // nor under a question: its buttons belong to the page
    if (!typing && dialog_ == nullptr && page_key() != key_) {
        build_page();
    }
}

void Ui::build_page() {
    const Palette& colors = theme(model_.settings.theme);
    const std::int32_t scrolled = key_.empty() || key_.substr(0, 1) != std::to_string(static_cast<int>(page_))
                                      ? 0
                                      : lv_obj_get_scroll_y(content_);
    free_handlers(handlers_);
    lv_obj_clean(content_);
    url_field_ = nullptr;
    token_field_ = nullptr;
    if (keyboard_ != nullptr) {
        lv_obj_add_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(content_, BOARD_H - kBar);
    }
    plain(content_);
    lv_obj_set_style_pad_all(content_, 20, 0);
    lv_obj_set_style_pad_row(content_, 16, 0);
    lv_obj_set_flex_flow(content_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(content_, LV_DIR_VER);
    lv_obj_set_style_text_color(content_, lv_color_hex(colors.text), 0);
    switch (page_) {
        case Page::Status: build_status(); break;
        case Page::Network: build_network(); break;
        case Page::Server: build_server(); break;
        case Page::Settings: build_settings(); break;
        case Page::Update: build_update(); break;
        case Page::About: build_about(); break;
    }
    key_ = page_key();
    lv_obj_update_layout(content_);
    lv_obj_scroll_to_y(content_, scrolled, LV_ANIM_OFF);
}

void Ui::build_status() {
    const Palette& colors = theme(model_.settings.theme);
    Text word = Text::st_unknown;
    std::uint32_t fill = colors.surface;
    std::uint32_t ink = colors.muted;
    switch (model_.state) {
        case EquipmentState::Standby: word = Text::st_standby; ink = colors.text; break;
        case EquipmentState::Transmitting: word = Text::st_tx; fill = colors.ok; ink = 0x000000; break;
        case EquipmentState::RfMuted: word = Text::st_muted; fill = colors.warning; ink = 0x000000; break;
        case EquipmentState::Alarm: word = Text::st_alarm; fill = colors.danger; ink = 0xFFFFFF; break;
        case EquipmentState::Unknown: break;
    }
    lv_obj_t* banner = lv_obj_create(content_);
    lv_obj_set_size(banner, LV_PCT(100), 220);
    lv_obj_set_style_bg_color(banner, lv_color_hex(fill), 0);
    lv_obj_set_style_border_color(banner, lv_color_hex(colors.border), 0);
    lv_obj_set_style_border_width(banner, 2, 0);
    lv_obj_remove_flag(banner, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(label(banner, tr(as_int(word)), 2, ink));

    if (model_.mute != NetMute::None) {
        Text note = Text::mute_pending;
        std::uint32_t color = colors.warning;
        if (model_.mute == NetMute::Confirmed) {
            note = Text::mute_confirmed;
            color = colors.ok;
        } else if (model_.mute == NetMute::Unconfirmed) {
            note = Text::mute_unconfirmed;
            color = colors.danger;
        } else if (model_.mute == NetMute::Failed) {
            note = Text::mute_failed;
            color = colors.danger;
        }
        label(content_, tr(as_int(note)), 1, color);
    }
    // the only order of this panel: it silences, it never starts anything
    lv_obj_t* mute = button(content_, tr(as_int(Text::mute_btn)), [this] { ask(true); }, colors.accent, colors.on_accent);
    lv_obj_set_size(mute, LV_PCT(100), 90);
    if (!model_.can_mute) {
        lv_obj_add_state(mute, LV_STATE_DISABLED);
    }
    label(content_, tr(as_int(Text::no_transmit)), 0, colors.muted);
}

void Ui::build_network() {
    const Palette& colors = theme(model_.settings.theme);
    const std::string saved = model_.settings.wifi_ssid.empty() ? std::string(tr(as_int(Text::wifi_none)))
                                                                : model_.settings.wifi_ssid;
    label(content_, "Wi-Fi: " + saved + (model_.wifi_address.empty() ? "" : "  -  " + model_.wifi_address), 1, colors.text);
    label(content_, std::string(tr(as_int(Text::cable))) + ": " + (model_.cable_text.empty() ? "-" : model_.cable_text), 0,
          colors.muted);
    lv_obj_t* actions = row(content_);
    button(actions, tr(as_int(model_.scanning ? Text::wifi_searching : Text::wifi_search)), [this] { actions_.scan(); },
           colors.accent, colors.on_accent);
    if (!model_.settings.wifi_ssid.empty()) {
        button(actions, tr(as_int(Text::wifi_forget)), [this] { actions_.forget(); }, colors.surface, colors.text);
    }
    if (!join_ssid_.empty()) {
        label(content_, join_ssid_ + " - " + tr(as_int(Text::wifi_password)), 0, colors.muted);
        lv_obj_t* line = row(content_);
        lv_obj_t* password = field(line, "", true, kMaxWifiPassword);
        button(
            line, tr(as_int(Text::wifi_connect)),
            [this, password] {
                const std::string ssid = join_ssid_;
                const std::string secret = lv_textarea_get_text(password);
                join_ssid_.clear();
                key_ += '*';
                actions_.join(ssid, secret);
            },
            colors.accent, colors.on_accent);
    }
    for (const Network& network : model_.networks) {
        lv_obj_t* item = button(
            content_, network.ssid + "   " + std::to_string(network.rssi) + " dBm",
            [this, network] {
                if (network.secure) {
                    join_ssid_ = network.ssid;
                    build_page();
                    lv_obj_scroll_to_y(content_, 0, LV_ANIM_OFF);
                } else {
                    actions_.join(network.ssid, "");
                }
            },
            colors.surface, colors.text);
        lv_obj_set_width(item, LV_PCT(100));
    }
}

void Ui::build_server() {
    const Palette& colors = theme(model_.settings.theme);
    label(content_, tr(as_int(Text::data_source)), 1, colors.text);
    lv_obj_t* sources = row(content_);
    for (const Source source : {Source::Usb, Source::Network}) {
        const bool here = model_.settings.source == source;
        button(sources, tr(as_int(source == Source::Usb ? Text::src_usb : Text::src_net)),
               [this, source] { actions_.set_source(source); }, here ? colors.accent : colors.surface,
               here ? colors.on_accent : colors.text);
    }
    label(content_, tr(as_int(Text::server_url)), 0, colors.muted);
    url_field_ = field(content_, model_.settings.server_url, false, kMaxServerUrl);
    lv_textarea_set_placeholder_text(url_field_, "https://synwave.local");
    label(content_, std::string(tr(as_int(Text::token))) + (model_.token_saved ? " - " + std::string(tr(as_int(Text::token_saved))) : ""),
          0, colors.muted);
    lv_obj_t* line = row(content_);
    token_field_ = field(line, "", true, kMaxToken);
    button(
        line, tr(as_int(Text::save)),
        [this] {
            const std::string url = lv_textarea_get_text(url_field_);
            const std::string token = lv_textarea_get_text(token_field_);
            if ((!url.empty() && !valid_server_url(url)) || (!token.empty() && !valid_token(token))) {
                label(content_, tr(as_int(Text::bad_value)), 1, theme(model_.settings.theme).danger);
                return;
            }
            actions_.set_server(url, token);
        },
        colors.accent, colors.on_accent);
    toggle(content_, tr(as_int(Text::allow_http)), model_.settings.allow_plain_http,
           [this](bool on) { actions_.set_allow_http(on); });
}

void Ui::build_settings() {
    const Palette& colors = theme(model_.settings.theme);
    label(content_, tr(as_int(Text::language)), 1, colors.text);
    lv_obj_t* languages = row(content_);
    for (int i = 0; i < static_cast<int>(kLanguages.size()); ++i) {
        const bool here = model_.settings.language == i;
        lv_obj_t* item = button(languages, kLanguageNames[static_cast<std::size_t>(i)], [this, i] { actions_.set_language(i); },
                                here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
        lv_obj_set_style_text_font(lv_obj_get_child(item, 0), &synwave_font_names, 0);
        lv_obj_set_width(item, 180);
    }
    label(content_, tr(as_int(Text::theme)), 1, colors.text);
    lv_obj_t* themes = row(content_);
    for (int i = 0; i < static_cast<int>(kThemes.size()); ++i) {
        const Palette& palette = theme(i);
        lv_obj_t* item = button(themes, palette.name, [this, i] { actions_.set_theme(i); }, palette.background, palette.text);
        lv_obj_set_style_text_font(lv_obj_get_child(item, 0), &synwave_font_latin_s, 0);
        lv_obj_set_style_border_width(item, model_.settings.theme == i ? 5 : 2, 0);
        lv_obj_set_style_border_color(item, lv_color_hex(palette.accent), 0);
        lv_obj_set_width(item, 148);
    }
    label(content_, tr(as_int(Text::brightness)), 1, colors.text);
    lv_obj_t* slider = lv_slider_create(content_);
    lv_obj_set_width(slider, LV_PCT(90));
    lv_obj_set_height(slider, 18);
    lv_slider_set_range(slider, kMinBrightness, kMaxBrightness);
    lv_slider_set_value(slider, model_.settings.brightness, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider, lv_color_hex(colors.border), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(colors.accent), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(colors.accent), LV_PART_KNOB);
    bind(slider, LV_EVENT_RELEASED, [this](lv_obj_t* object) { actions_.set_brightness(static_cast<int>(lv_slider_get_value(object))); });
}

void Ui::build_update() {
    const Palette& colors = theme(model_.settings.theme);
    label(content_, std::string(tr(as_int(Text::version))) + " " + model_.version, 1, colors.text);
    toggle(content_, tr(as_int(Text::upd_github)), model_.settings.update_github,
           [this](bool on) { actions_.set_update_github(on); });
    toggle(content_, tr(as_int(Text::upd_package)), model_.settings.update_package,
           [this](bool on) { actions_.set_update_package(on); });

    lv_obj_t* buttons = row(content_);
    const bool busy = model_.update == UpdatePhase::Checking || model_.update == UpdatePhase::Downloading;
    lv_obj_t* check = button(buttons, tr(as_int(Text::upd_check)), [this] { actions_.check_update(); }, colors.surface, colors.text);
    if (busy || !model_.settings.update_github) {
        lv_obj_add_state(check, LV_STATE_DISABLED);
    }
    lv_obj_t* receive = button(
        buttons, tr(as_int(model_.update == UpdatePhase::Waiting ? Text::cancel : Text::upd_receive)),
        [this] { actions_.receive(model_.update != UpdatePhase::Waiting); }, colors.surface, colors.text);
    if (busy || !model_.settings.update_package) {
        lv_obj_add_state(receive, LV_STATE_DISABLED);
    }
    if (model_.update == UpdatePhase::Available || model_.update == UpdatePhase::Ready) {
        lv_obj_t* install = button(buttons, tr(as_int(Text::upd_install)), [this] { ask_code(false); }, colors.accent,
                                   colors.on_accent);
        if (!model_.code_set || model_.state == EquipmentState::Transmitting) {
            lv_obj_add_state(install, LV_STATE_DISABLED);
        }
    }
    lv_obj_t* code_row = row(content_);
    button(code_row, tr(as_int(model_.code_set ? Text::code_change : Text::code_set)), [this] { ask_code(true); },
           colors.surface, colors.text);
    if (!model_.code_set) {
        label(code_row, tr(as_int(Text::code_none)), 0, colors.muted);
    } else if (model_.state == EquipmentState::Transmitting) {
        label(code_row, tr(as_int(Text::upd_on_air)), 0, colors.warning);
    }

    std::string status;
    std::uint32_t color = colors.text;
    switch (model_.update) {
        case UpdatePhase::Idle:
            status = model_.settings.update_github || model_.settings.update_package ? "" : tr(as_int(Text::upd_off));
            color = colors.muted;
            break;
        case UpdatePhase::Checking: status = tr(as_int(Text::upd_checking)); break;
        case UpdatePhase::UpToDate: status = tr(as_int(Text::upd_none)); color = colors.ok; break;
        case UpdatePhase::Available: status = std::string(tr(as_int(Text::upd_available))) + " " + model_.update_version; break;
        case UpdatePhase::Downloading:
            status = std::string(tr(as_int(Text::upd_downloading))) + " " + std::to_string(model_.update_percent) + " %";
            break;
        case UpdatePhase::Ready: status = std::string(tr(as_int(Text::upd_ready))) + " " + model_.update_version; color = colors.ok; break;
        case UpdatePhase::Failed:
            status = std::string(tr(as_int(Text::upd_failed))) + ": " + model_.update_reason;
            color = colors.danger;
            break;
        case UpdatePhase::Waiting:
            status = std::string(tr(as_int(Text::upd_waiting))) + "  -  " + (model_.wifi_address.empty() ? model_.cable_text : model_.wifi_address) +
                     ":8480  -  " + tr(as_int(Text::upd_code)) + " " + model_.receive_code;
            break;
    }
    if (!status.empty()) {
        lv_obj_t* note = label(content_, status, 1, color);
        lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(note, LV_PCT(100));
    }
}

void Ui::build_about() {
    const Palette& colors = theme(model_.settings.theme);
    label(content_, "SYNWAVE-HMI", 1, colors.text);
    label(content_, std::string(tr(as_int(Text::version))) + ": " + model_.version, 1, colors.muted);
    label(content_, std::string(tr(as_int(Text::about_board))) + ": " + model_.board, 1, colors.muted);
    label(content_, std::string(tr(as_int(Text::about_link))) + ": " + std::to_string(model_.dropped_frames), 1, colors.muted);
    label(content_, "Copyright (C) JuanenRac (Electro Hobby 3D)", 0, colors.muted);
    label(content_, "GPL-3.0-or-later", 0, colors.muted);
    label(content_, tr(as_int(Text::no_transmit)), 1, colors.text);
}

}  // namespace synwave::hmi
