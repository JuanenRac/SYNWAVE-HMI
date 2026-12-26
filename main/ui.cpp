// =============================================================================
// SYNWAVE - main/ui.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// See ui.hpp. Layout for 1024 x 600: a bar on top, the pages on the left and the page on the right.
#include "phone_text.hpp"
#include "ui.hpp"

#include <utility>

#include "screen_text.hpp"
#include "simulated.hpp"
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
constexpr int kMenu = 140;
constexpr int kClock = 92;  // the time, in the top right corner
constexpr int BOARD_W = 1024;
constexpr int BOARD_H = 600;

int as_int(Text id) { return static_cast<int>(id); }

const lv_font_t* font_of(int language, int size) { return screen_font(language, size); }

}  // namespace

const lv_font_t* screen_font(int language, int size) {
    const std::string lang = kLanguages[static_cast<std::size_t>(language)];
    if (lang == "ja") {
        return size == 0 ? &synwave_font_ja_s : (size == 1 ? &synwave_font_ja_m : &synwave_font_ja_l);
    }
    if (lang == "zh") {
        return size == 0 ? &synwave_font_zh_s : (size == 1 ? &synwave_font_zh_m : &synwave_font_zh_l);
    }
    return size == 0 ? &synwave_font_latin_s : (size == 1 ? &synwave_font_latin_m : &synwave_font_latin_l);
}

namespace {

void plain(lv_obj_t* object) {
    lv_obj_set_style_bg_opa(object, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(object, 0, 0);
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_set_style_radius(object, 0, 0);
}

// The word of the state of the equipment and the colour that goes with it.
std::pair<Text, std::uint32_t> state_of(EquipmentState state, const Palette& colors) {
    switch (state) {
        case EquipmentState::Standby: return {Text::st_standby, colors.text};
        case EquipmentState::Transmitting: return {Text::st_tx, colors.ok};
        case EquipmentState::RfMuted: return {Text::st_muted, colors.warning};
        case EquipmentState::Alarm: return {Text::st_alarm, colors.danger};
        case EquipmentState::Unknown: break;
    }
    return {Text::st_unknown, colors.muted};
}

// Set while a finger held on a sign has not left it.
constexpr lv_obj_flag_t kHeld = LV_OBJ_FLAG_USER_1;

// The words that have a sign, on whatever button they are. Alone: everyday actions whose sign says enough. With the
// words: what stops, restarts, removes something kept, changes what goes on air, or whose sign alone would not be clear.
struct Sign {
    Text words;
    const char* symbol;
    bool alone;
};
constexpr Sign kSigns[] = {
    {Text::cancel, LV_SYMBOL_CLOSE, true},
    {Text::save, LV_SYMBOL_SAVE, true},
    {Text::cfg_edit, LV_SYMBOL_EDIT, true},
    {Text::mx_edit, LV_SYMBOL_EDIT, true},
    {Text::ed_add, LV_SYMBOL_PLUS, true},
    {Text::ed_delete, LV_SYMBOL_TRASH, true},
    {Text::mx_remove, LV_SYMBOL_TRASH, true},
    {Text::ed_turn_on, LV_SYMBOL_PLAY, true},
    {Text::ed_turn_off, LV_SYMBOL_PAUSE, true},
    {Text::list_prev, LV_SYMBOL_LEFT, true},
    {Text::list_next, LV_SYMBOL_RIGHT, true},
    {Text::setup_back, LV_SYMBOL_LEFT, true},
    {Text::upd_check, LV_SYMBOL_REFRESH, true},
    {Text::wifi_search, LV_SYMBOL_REFRESH, true},
    {Text::yes, LV_SYMBOL_OK, false},
    {Text::mx_check, LV_SYMBOL_OK, false},
    {Text::mx_new, LV_SYMBOL_PLUS, false},
    {Text::mx_save_as, LV_SYMBOL_SAVE, false},
    {Text::dn_add_input, LV_SYMBOL_PLUS, false},
    {Text::dn_add_dest, LV_SYMBOL_PLUS, false},
    {Text::wifi_connect, LV_SYMBOL_WIFI, false},
    {Text::wifi_forget, LV_SYMBOL_TRASH, false},
    {Text::restart, LV_SYMBOL_REFRESH, false},
    {Text::reset, LV_SYMBOL_WARNING, false},
    {Text::upd_install, LV_SYMBOL_DOWNLOAD, false},
    {Text::upd_receive, LV_SYMBOL_UPLOAD, false},
    {Text::card_export, LV_SYMBOL_SAVE, false},
    {Text::card_import, LV_SYMBOL_UPLOAD, false},
    {Text::card_apply, LV_SYMBOL_OK, false},
    {Text::ack_btn, LV_SYMBOL_OK, false},
    {Text::clear_btn, LV_SYMBOL_TRASH, false},
    {Text::cfg_rollback, LV_SYMBOL_LOOP, false},
    {Text::tn_apply, LV_SYMBOL_OK, false},
    {Text::tn_undo, LV_SYMBOL_LOOP, false},
    {Text::ed_cancel_override, LV_SYMBOL_CLOSE, false},
    {Text::ews_launch, LV_SYMBOL_WARNING, false},
    {Text::ews_end, LV_SYMBOL_STOP, false},
};

// A shape of its own for each state, so that it is not told by the colour alone.
const char* state_symbol(EquipmentState state) {
    switch (state) {
        case EquipmentState::Standby: return LV_SYMBOL_PAUSE;
        case EquipmentState::Transmitting: return LV_SYMBOL_GPS;
        case EquipmentState::RfMuted: return LV_SYMBOL_MUTE;
        case EquipmentState::Alarm: return LV_SYMBOL_BELL;
        case EquipmentState::Unknown: break;
    }
    return LV_SYMBOL_MINUS;
}

void free_handlers(std::vector<std::function<void(lv_obj_t*)>*>& handlers) {
    for (auto* handler : handlers) {
        delete handler;
    }
    handlers.clear();
}

}  // namespace

Ui::Ui(Model model, Actions actions) : model_(std::move(model)), actions_(std::move(actions)) {}

const lv_font_t* Ui::font_of_screen(int size) const { return font_of(model_.settings.language, size); }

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
    lv_obj_set_style_radius(object, 8, 0);
    // a button on the colour of the cards keeps an edge, or it would be lost on them
    if (fill == theme(model_.settings.theme).surface) {
        lv_obj_set_style_border_width(object, 1, 0);
        lv_obj_set_style_border_color(object, lv_color_hex(theme(model_.settings.theme).border), 0);
    }
    lv_obj_set_style_pad_hor(object, 18, 0);
    lv_obj_set_style_pad_ver(object, 12, 0);
    lv_obj_center(label(object, value, 1, ink));
    // a press held to read the words of a sign is not an order
    bind(object, LV_EVENT_CLICKED, [action = std::move(action)](lv_obj_t* target) {
        if (lv_obj_has_flag(target, kHeld)) {
            lv_obj_remove_flag(target, kHeld);
            return;
        }
        action();
    });
    for (const Sign& one : kSigns) {
        if (value == tr(as_int(one.words))) {
            sign(object, one.symbol, one.alone);
            break;
        }
    }
    return object;
}

// Puts a sign on a button made with words. Alone, the words are hidden and a finger held on the button shows them;
// otherwise the sign stands before them. The words stay the first child, where the callers look for them.
void Ui::sign(lv_obj_t* object, const char* symbol, bool alone) {
    lv_obj_t* words = lv_obj_get_child(object, 0);
    const std::uint32_t ink = lv_color_to_u32(lv_obj_get_style_text_color(words, LV_PART_MAIN)) & 0xFFFFFF;
    lv_obj_t* icon = lv_label_create(object);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(ink), 0);
    lv_obj_center(icon);
    if (!alone) {
        lv_obj_set_flex_flow(object, LV_FLEX_FLOW_ROW_REVERSE);
        lv_obj_set_flex_align(object, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(object, 12, 0);
        return;
    }
    lv_obj_add_flag(words, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_min_width(object, 72, 0);
    lv_obj_set_style_min_height(object, 48, 0);
    // not through bind(): the handlers of a page are freed before its buttons are deleted, and these also run then
    lv_obj_add_event_cb(object, &Ui::on_sign, LV_EVENT_ALL, this);
}

void Ui::on_sign(lv_event_t* event) {
    Ui* ui = static_cast<Ui*>(lv_event_get_user_data(event));
    lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(event));
    switch (lv_event_get_code(event)) {
        case LV_EVENT_PRESSED: lv_obj_remove_flag(target, kHeld); break;
        case LV_EVENT_LONG_PRESSED:
            lv_obj_add_flag(target, kHeld);
            ui->show_tip(target);
            break;
        case LV_EVENT_RELEASED:
        case LV_EVENT_PRESS_LOST:
        case LV_EVENT_DELETE: ui->hide_tip(); break;
        default: break;
    }
}

// The words of a sign, over it and inside the screen.
void Ui::show_tip(lv_obj_t* object) {
    hide_tip();
    const Palette& colors = theme(model_.settings.theme);
    tip_ = label(lv_layer_top(), lv_label_get_text(lv_obj_get_child(object, 0)), 1, colors.text);
    lv_obj_set_style_bg_color(tip_, lv_color_hex(colors.background), 0);
    lv_obj_set_style_bg_opa(tip_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(tip_, 2, 0);
    lv_obj_set_style_border_color(tip_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_radius(tip_, 8, 0);
    lv_obj_set_style_pad_all(tip_, 10, 0);
    lv_obj_update_layout(object);
    lv_obj_update_layout(tip_);
    lv_area_t at;
    lv_obj_get_coords(object, &at);
    const std::int32_t width = lv_obj_get_width(tip_);
    const std::int32_t height = lv_obj_get_height(tip_);
    std::int32_t x = (at.x1 + at.x2 - width) / 2;
    x = x < 4 ? 4 : (x + width > BOARD_W - 4 ? BOARD_W - 4 - width : x);
    const std::int32_t above = at.y1 - height - 6;
    lv_obj_set_pos(tip_, x, above < 4 ? at.y2 + 6 : above);
}

void Ui::hide_tip() {
    if (tip_ != nullptr) {
        lv_obj_delete_async(tip_);
        tip_ = nullptr;
    }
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
    lv_obj_set_width(object, secret ? 490 : 560);
    lv_obj_set_style_bg_color(object, lv_color_hex(colors.background), 0);
    lv_obj_set_style_text_color(object, lv_color_hex(colors.text), 0);
    lv_obj_set_style_border_color(object, lv_color_hex(colors.border), 0);
    lv_obj_set_style_text_font(object, &synwave_font_latin_m, 0);
    bind(object, LV_EVENT_CLICKED, [this](lv_obj_t* target) { keyboard_for(target); });
    if (secret) {
        eye(parent, object);
    }
    return object;
}

// Every secret field has one (tests/test_build_settings.cpp). The field starts hidden.
lv_obj_t* Ui::eye(lv_obj_t* parent, lv_obj_t* textarea) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* object = lv_button_create(parent);
    lv_obj_set_size(object, 56, 48);
    lv_obj_set_style_bg_color(object, lv_color_hex(colors.border), 0);
    lv_obj_set_style_shadow_width(object, 0, 0);
    lv_obj_set_style_radius(object, 6, 0);
    lv_obj_t* icon = lv_label_create(object);
    lv_label_set_text(icon, LV_SYMBOL_EYE_CLOSE);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(icon);
    bind(object, LV_EVENT_CLICKED, [textarea, icon](lv_obj_t*) {
        const bool hidden = lv_textarea_get_password_mode(textarea);
        lv_textarea_set_password_mode(textarea, !hidden);
        lv_label_set_text(icon, hidden ? LV_SYMBOL_EYE_OPEN : LV_SYMBOL_EYE_CLOSE);
    });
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
        dialog_keys_ = nullptr;
        dialog_live_.clear();
    }
    phone_shown_.clear();
    clock_shown_.clear();
    clock_now_ = nullptr;
    clock_state_ = nullptr;
    phone_left_ = nullptr;
}

void Ui::ask_code(Question next) { keypad(false, next); }

// A person signed in only confirms. Without one, the technician code comes first, and only where the server has no PIN
// sign in: with it, nothing is offered.
void Ui::protect(Question next) {
    if (!model_.user.empty()) {
        ask(next);
    } else if (!model_.pin_mode) {
        ask_code(next);
    }
}

void Ui::define_code() { keypad(true, Question::Install); }

// The keypad covers the lower part, the fields the upper one.
void Ui::keypad(bool define, Question next) {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    dialog_ = lv_obj_create(lv_screen_active());
    // the bar on top stays uncovered: stop and mute are never out of reach
    lv_obj_set_size(dialog_, BOARD_W, BOARD_H - kBar);
    lv_obj_set_pos(dialog_, 0, kBar);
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
        lv_obj_set_size(input, 260, 48);
        lv_obj_set_pos(input, 440, 4 + i * 56);
        lv_obj_set_pos(eye(dialog_, input), 708, 4 + i * 56);
        lv_obj_set_style_text_font(input, &synwave_font_latin_m, 0);
        bind(input, LV_EVENT_CLICKED, [keys](lv_obj_t* target) { lv_keyboard_set_textarea(keys, target); });
        code_fields_[i] = input;
    }
    lv_keyboard_set_textarea(keys, code_fields_[0]);
    bind(keys, LV_EVENT_READY, [this, define, next](lv_obj_t*) { submit_code(define, next); });
    bind(keys, LV_EVENT_CANCEL, [this](lv_obj_t*) { close_dialog(); });

    code_note_ = label(dialog_, "", 0, colors.danger);
    lv_obj_set_pos(code_note_, 40, 190);
    lv_obj_t* cancel = button(dialog_, tr(as_int(Text::cancel)), [this] { close_dialog(); }, colors.border, 0xFFFFFF);
    lv_obj_set_pos(cancel, 780, 10);
    lv_obj_t* accept = button(dialog_, tr(as_int(Text::yes)), [this, define, next] { submit_code(define, next); },
                              colors.accent, colors.on_accent);
    lv_obj_set_pos(accept, 780, 90);
}

void Ui::submit_code(bool define, Question next) {
    const auto value = [this](int i) {
        return code_fields_[i] == nullptr ? std::string() : std::string(lv_textarea_get_text(code_fields_[i]));
    };
    CodeResult result = CodeResult::Invalid;
    if (define) {
        const bool change = code_fields_[2] != nullptr;
        const std::string code = value(change ? 1 : 0);
        if (code != value(change ? 2 : 1)) {
            lv_label_set_text(code_note_, tr(as_int(Text::code_mismatch)));
            return;
        }
        result = actions_.set_code ? actions_.set_code(change ? value(0) : std::string(), code) : CodeResult::Invalid;
    } else {
        result = actions_.check_code ? actions_.check_code(value(0)) : CodeResult::NotSet;
    }
    if (result == CodeResult::Ok) {
        if (define) {
            model_.code_set = true;
            close_dialog();
            key_.clear();
        } else {
            if (next == Question::Clock) {
                clock_window();  // nothing to confirm: it only opens the window
                return;
            }
            // the second confirmation
            ask(next);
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

void Ui::ask(Question question) {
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
    Text words = Text::mute_question;
    switch (question) {
        case Question::Mute: break;
        case Question::Stop: words = Text::stop_question; break;
        case Question::RenewHoldover: words = Text::holdover_renew_q; break;
        case Question::Install: words = Text::upd_question; break;
        case Question::Restart: words = Text::restart_q; break;
        case Question::Reset: words = Text::reset_q; break;
        case Question::Source: words = Text::source_q; break;
        case Question::Streams: words = pending_question_; break;
        case Question::ChainNetwork: words = Text::mx_q_apply; break;
        case Question::Tune: words = Text::tn_question; break;
        case Question::Analyzer: words = pending_key_ == kReceptionSwitchPath ? Text::rx_question : Text::rf_question; break;
        case Question::Arm: words = Text::arm_q; break;
        case Question::ClearFault: words = Text::clear_q; break;
        case Question::PlainHttp: words = Text::http_q; break;
        case Question::Processor: words = Text::proc_q; break;
        case Question::Edit: words = Text::ed_q_apply; break;
        case Question::EnableEdit: words = Text::set_q_enable; break;
        case Question::EwsStart: words = Text::ews_q_launch; break;
        case Question::EwsStop: words = Text::ews_q_end; break;
        case Question::EwsAllow: words = Text::ews_q_allow; break;
        case Question::CardImport: words = Text::card_q_import; break;
        case Question::CardPasswords: words = Text::card_q_passwords; break;
        case Question::Phones: break;  // its own words, below
        case Question::Clock: break;   // asked for by its code only
        case Question::Write:
            words = pending_key_.empty()                ? Text::cfg_rollback_q
                    : pending_apply_ == Apply::LiveGap ? Text::cfg_apply_gap_q
                                                       : Text::cfg_apply_q;
            break;
    }
    std::string asked_words = question == Question::Phones ? phone_text(PhoneText::question, model_.settings.language) : tr(as_int(words));
    if (question == Question::ClearFault || question == Question::Arm) {
        asked_words += "\n" + pending_literal_;  // the alarm that would be cleared, or where it would go
    }
    lv_obj_t* asked = label(dialog_, asked_words, 1, colors.text);
    lv_label_set_long_mode(asked, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(asked, LV_PCT(95));
    lv_obj_set_style_text_align(asked, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* buttons = row(dialog_);
    lv_obj_set_flex_align(buttons, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    button(buttons, tr(as_int(Text::cancel)), [this] { close_dialog(); }, colors.border, 0xFFFFFF);
    button(
        buttons, tr(as_int(Text::yes)),
        [this, question] {
            close_dialog();
            switch (question) {
                case Question::Mute: actions_.mute(); break;
                case Question::Phones: phone_window(); break;
                case Question::Clock: clock_window(); break;
                case Question::Stop: actions_.stop(); break;
                case Question::RenewHoldover: actions_.renew_holdover(); break;
                case Question::Install: actions_.install_update(); break;
                case Question::Restart: actions_.restart(); break;
                case Question::Reset: actions_.reset(); break;
                case Question::Streams:
                    if (actions_.stations) {
                        actions_.stations(pending_key_, pending_literal_);
                    }
                    break;
                case Question::ChainNetwork:
                    if (actions_.chain_network) {
                        actions_.chain_network(net_draft_);
                    }
                    break;
                case Question::Tune:
                    if (actions_.tune) {
                        actions_.tune(pending_literal_);
                        tune_hz_.reset();
                        tune_span_.reset();
                        tune_gain_.reset();
                    }
                    break;
                case Question::Analyzer:
                    if (actions_.analyzer) {
                        actions_.analyzer(pending_key_, pending_literal_);
                    }
                    break;
                case Question::Processor:
                    if (actions_.processor) {
                        actions_.processor(pending_key_, pending_literal_);
                    }
                    break;
                case Question::Source:
                    if (actions_.select_source) {
                        actions_.select_source(pending_key_, pending_literal_);
                    }
                    break;
                case Question::Arm:
                    if (actions_.order) {
                        actions_.order({OrderKind::Arm, model_.detail.boot_id, pending_key_, model_.detail.generation});
                    }
                    break;
                case Question::ClearFault:
                    if (actions_.order) {
                        actions_.order({OrderKind::ClearFault, pending_key_, {}, -1});
                    }
                    break;
                case Question::PlainHttp: actions_.set_allow_http(true); break;
                case Question::EwsStart:
                case Question::EwsStop:
                    if (actions_.ews) {
                        actions_.ews(question == Question::EwsStart);
                    }
                    break;
                case Question::EwsAllow:
                    if (actions_.set_ews) {
                        actions_.set_ews(true);
                    }
                    break;
                case Question::CardImport:
                    if (actions_.card_import) {
                        actions_.card_import(card_passphrase_);
                    }
                    card_passphrase_.clear();
                    break;
                case Question::CardPasswords:
                    if (actions_.set_card_passwords) {
                        actions_.set_card_passwords(true);
                    }
                    break;
                case Question::Edit:
                    if (actions_.edit) {
                        actions_.edit(pending_change_);
                    }
                    break;
                case Question::EnableEdit:
                    if (actions_.set_editing) {
                        actions_.set_editing(pending_editing_, true);
                    }
                    break;
                case Question::Write:
                    if (actions_.write) {
                        // the person has just confirmed: what is not a live change carries it to the server
                        actions_.write(pending_key_, pending_literal_, model_.detail.equipment.generation,
                                       pending_key_.empty() || pending_apply_ != Apply::Live);
                    }
                    break;
            }
        },
        colors.accent, colors.on_accent);
}

void Ui::show_server(bool server) {
    server_tab_ = server;
    show(Page::Network);
}

void Ui::show_power(std::size_t part) {
    power_part_ = part;
    show(Page::Power);
}

void Ui::show_fm(std::size_t tab) {
    fm_tab_ = tab;
    show(Page::Fm);
}

void Ui::show_dab(std::size_t tab) {
    dab_tab_ = tab;
    show(Page::Dab);
}

void Ui::show_rf(std::size_t part) {
    rf_part_ = part;
    rebuild();
}

void Ui::show(Page page) {

    if (page_ == Page::Update && page != Page::Update && model_.update == UpdatePhase::Waiting && actions_.receive) {
        actions_.receive(false);
    }
    page_ = page;
    if (actions_.watch) {
        actions_.watch(watched());
    }
    holding_ = false;
    list_offset_ = 0;
    open_list(0);
    rebuild();
}

// What the open page needs read besides the usual (net::watch).
int Ui::watched() const {
    switch (page_) {
        case Page::Fm: return fm_tab_ == 3 && model_.settings.analyzer_screens ? 5 : 1;
        case Page::Dab: return dab_tab_ == 3 && model_.settings.analyzer_screens ? 6 : (dab_tab_ == 2 ? 12 : 2);
        case Page::Config: return 3;
        case Page::History: return 4;
        case Page::Alarms: return 7;
        case Page::Transmitter: return 15;
        case Page::Signal: return 30;
        case Page::Power: return 9;
        case Page::Rds: return 10;
        case Page::Level: return 11;
        case Page::Outputs: return 13;
        case Page::Processor: return 16;
        case Page::Audio: return 17;
        case Page::Stations: return streams_tab_ ? 8 : 0;
        case Page::System: return 14;
        default: return 0;
    }
}

void Ui::show_history(std::size_t quantity, std::size_t span) {
    history_quantity_ = quantity < kMainCount ? quantity : 0;
    history_span_ = span < sizeof kHistorySpans / sizeof kHistorySpans[0] ? span : 0;
    show(Page::History);
}

ListKind Ui::page_list() const {
    if (page_ == Page::Stations && !streams_tab_) {
        return inputs_tab_ ? ListKind::Inputs : ListKind::Stations;
    }
    // with a server the alarms page has its own, fuller, reading
    return page_ == Page::Alarms && !model_.server_set ? ListKind::Alarms : ListKind::None;
}

void Ui::open_list(std::size_t offset) {
    list_offset_ = offset;
    model_.list = ListPage();  // the rows of another page are not left on this one
    model_.list_state = page_list() == ListKind::None ? ListState::Idle : ListState::Waiting;
    if (actions_.open_list) {
        actions_.open_list(page_list(), offset);
    }
}

void Ui::show_stations(bool inputs) {
    inputs_tab_ = inputs;
    streams_tab_ = false;
    show(Page::Stations);
}

void Ui::show_streams() {
    inputs_tab_ = false;
    streams_tab_ = true;
    show(Page::Stations);
}

void Ui::rebuild() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* screen = lv_screen_active();
    live_.clear();
    dialog_live_.clear();
    lv_obj_clean(screen);
    keyboard_ = nullptr;
    dialog_ = nullptr;
    holding_ = false;
    // on_event calls a copy, so the handler that asked for this can be freed now
    free_handlers(fixed_handlers_);
    free_handlers(handlers_);

    lv_obj_set_style_bg_color(screen, lv_color_hex(colors.background), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    // the widgets of LVGL itself (keyboard, text boxes, roller, drop-down) take the colours of the theme of the screen
    lv_display_t* display = lv_display_get_default();
    const bool dark = ((colors.background >> 16) & 0xFF) < 0x80;
    lv_display_set_theme(display, lv_theme_default_init(display, lv_color_hex(colors.accent), lv_color_hex(colors.border), dark,
                                                        LV_FONT_DEFAULT));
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
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    // the name in the two colours of the banner
    const auto brand = [this, bar](const char* words, std::uint32_t color, int x) {
        lv_obj_t* part = label(bar, words, 1, color);
        lv_obj_set_style_text_font(part, &synwave_font_latin_m, 0);
        lv_obj_set_style_text_letter_space(part, 2, 0);
        lv_obj_align(part, LV_ALIGN_LEFT_MID, x, 0);
        lv_obj_update_layout(part);
        return x + lv_obj_get_width(part) + 2;
    };
    const int after = brand("WAVE", colors.accent, brand("SYN", colors.text, 16));
    state_chip_ = lv_obj_create(bar);
    lv_obj_set_size(state_chip_, LV_SIZE_CONTENT, 38);
    lv_obj_set_style_bg_color(state_chip_, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_width(state_chip_, 1, 0);
    lv_obj_set_style_radius(state_chip_, 19, 0);
    lv_obj_set_style_pad_all(state_chip_, 0, 0);
    lv_obj_set_style_pad_hor(state_chip_, 14, 0);
    lv_obj_set_style_pad_column(state_chip_, 8, 0);
    lv_obj_set_flex_flow(state_chip_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(state_chip_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(state_chip_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(state_chip_, LV_ALIGN_LEFT_MID, after + 14, 0);
    state_dot_ = lv_label_create(state_chip_);
    lv_label_set_text(state_dot_, LV_SYMBOL_MINUS);
    lv_obj_set_style_text_font(state_dot_, &lv_font_montserrat_14, 0);
    state_label_ = label(state_chip_, "", 0, colors.text);
    // the link to the data is an icon in the colour of how it is; touching it opens the page that says it in words
    link_button_ = button(
        bar, LV_SYMBOL_USB,
        [this] {
            show(Page::Network);
            show_server(true);
        },
        colors.surface, colors.muted);
    lv_obj_set_style_pad_all(link_button_, 0, 0);
    lv_obj_set_size(link_button_, 64, 44);
    lv_obj_set_style_text_font(lv_obj_get_child(link_button_, 0), &lv_font_montserrat_32, 0);
    // the time, in the corner; touching it opens the time zone and the internet time
    clock_button_ = button(
        bar, "",
        [this] {
            if (model_.code_set && model_.user.empty()) {
                ask_code(Question::Clock);
            } else {
                clock_window();
            }
        },
        colors.surface, colors.text);
    lv_obj_set_style_pad_all(clock_button_, 0, 0);
    lv_obj_set_size(clock_button_, kClock, 44);
    lv_obj_align(clock_button_, LV_ALIGN_RIGHT_MID, -12, 0);
    // a small sign in its corner: the time shown is that of a computer that has not synchronised it
    clock_mark_ = lv_label_create(clock_button_);
    lv_label_set_text(clock_mark_, LV_SYMBOL_WARNING);
    lv_obj_set_style_text_font(clock_mark_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(clock_mark_, lv_color_hex(colors.warning), 0);
    lv_obj_align(clock_mark_, LV_ALIGN_TOP_RIGHT, -2, 1);
    lv_obj_add_flag(clock_mark_, LV_OBJ_FLAG_HIDDEN);
    // stop and mute are on every page, apart from the rest; neither starts anything, and both ask first
    const auto order = [this, bar](Text words, Question question, std::uint32_t fill, std::uint32_t ink) {
        lv_obj_t* item = button(bar, tr(as_int(words)), [this, question] { ask(question); }, fill, ink);
        lv_obj_set_style_pad_ver(item, 6, 0);
        lv_obj_set_style_pad_hor(item, 14, 0);
        lv_obj_t* inside = lv_obj_get_child(item, 0);
        lv_obj_set_style_text_font(inside, font_of(model_.settings.language, 0), 0);
        lv_obj_set_height(item, 44);
        return item;
    };
    // silencing the RF is a crossed speaker, large enough to hit; it asks before doing anything
    mute_bar_ = button(bar, LV_SYMBOL_MUTE, [this] { ask(Question::Mute); }, colors.surface, colors.text);
    lv_obj_set_style_pad_all(mute_bar_, 0, 0);
    lv_obj_set_size(mute_bar_, 96, 48);
    lv_obj_set_style_text_font(lv_obj_get_child(mute_bar_, 0), &lv_font_montserrat_32, 0);
    lv_obj_set_style_border_width(mute_bar_, 2, 0);
    lv_obj_set_style_border_color(mute_bar_, lv_color_hex(colors.accent), 0);
    lv_obj_align(mute_bar_, LV_ALIGN_RIGHT_MID, -(12 + kClock + 14), 0);
    stop_bar_ = order(Text::stop_short, Question::Stop, colors.accent, colors.on_accent);
    // the symbol of stop comes from the built-in font
    lv_obj_t* stop_words = lv_obj_get_child(stop_bar_, 0);
    lv_label_set_text(stop_words, tr(as_int(Text::stop_short)));
    lv_obj_t* square = lv_obj_create(stop_bar_);
    plain(square);
    lv_obj_set_size(square, 12, 12);
    lv_obj_set_style_bg_opa(square, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(square, lv_color_hex(colors.on_accent), 0);
    lv_obj_remove_flag(square, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(square, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_align(stop_words, LV_ALIGN_CENTER, 10, 0);
    lv_obj_set_width(stop_bar_, 120);

    build_menu(screen);
    content_ = lv_obj_create(screen);
    plain(content_);
    lv_obj_set_pos(content_, kMenu, kBar);
    lv_obj_set_size(content_, BOARD_W - kMenu, BOARD_H - kBar);
    // the one notice of simulated data: a yellow S in the top bar, whose words show while a finger is held on it
    simulated_badge_ = button(bar, tr(as_int(Text::simulated)), [] {}, colors.warning, 0x000000);
    sign(simulated_badge_, "S", true);
    lv_obj_set_style_min_width(simulated_badge_, 0, 0);
    lv_obj_set_style_min_height(simulated_badge_, 0, 0);
    lv_obj_set_style_pad_all(simulated_badge_, 0, 0);
    lv_obj_set_size(simulated_badge_, 40, 40);
    lv_obj_set_style_radius(simulated_badge_, LV_RADIUS_CIRCLE, 0);
    building_fixed_ = false;
    show_link();
    build_page();
}

void Ui::menu_item(lv_obj_t* menu, Page page) {
    const Palette& colors = theme(model_.settings.theme);
    const bool here = rail_of(page_) == page;
    Text name = Text::nav_home;
    const char* symbol = LV_SYMBOL_HOME;
    switch (page) {
        case Page::Signal: name = Text::area_signal; symbol = LV_SYMBOL_SHUFFLE; break;
        case Page::Rf: name = Text::area_rf; symbol = LV_SYMBOL_GPS; break;
        case Page::Alarms: name = Text::nav_alarms; symbol = LV_SYMBOL_BELL; break;
        case Page::Maintenance: name = Text::area_maintenance; symbol = LV_SYMBOL_SETTINGS; break;
        default: break;
    }
    lv_obj_t* item = lv_button_create(menu);
    lv_obj_set_size(item, LV_PCT(100), 100);
    lv_obj_set_style_shadow_width(item, 0, 0);
    lv_obj_set_style_radius(item, 14, 0);
    lv_obj_set_style_pad_all(item, 0, 0);
    lv_obj_set_style_pad_row(item, 8, 0);
    lv_obj_set_style_bg_color(item, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_width(item, here ? 3 : 1, 0);
    lv_obj_set_style_border_color(item, lv_color_hex(here ? colors.accent : colors.border), 0);
    lv_obj_set_flex_flow(item, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(item, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(item, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t* icon = lv_label_create(item);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(here ? colors.accent : colors.muted), 0);
    lv_obj_t* words = label(item, tr(as_int(name)), 0, colors.text);
    lv_label_set_long_mode(words, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(words, LV_PCT(100));
    lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_letter_space(words, -1, 0);
    bind(item, LV_EVENT_CLICKED, [this, page](lv_obj_t*) {
        status_all_ = false;
        show(page);
    });
}

// Five groups, the same whatever the transmitter does: what changes with the mode is inside them.
void Ui::build_menu(lv_obj_t* screen) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* menu = lv_obj_create(screen);
    plain(menu);
    lv_obj_set_pos(menu, 0, kBar);
    lv_obj_set_size(menu, kMenu, BOARD_H - kBar);
    lv_obj_set_style_bg_opa(menu, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(menu, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_width(menu, 1, 0);
    lv_obj_set_style_border_side(menu, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_border_color(menu, lv_color_hex(colors.border), 0);
    lv_obj_set_style_pad_all(menu, 8, 0);
    lv_obj_set_style_pad_hor(menu, 5, 0);
    lv_obj_set_style_pad_row(menu, 7, 0);
    lv_obj_set_flex_flow(menu, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(menu, LV_OBJ_FLAG_SCROLLABLE);
    for (const Page group : kRail) {
        menu_item(menu, group);
    }
}

void Ui::show_link() {
    const Palette& colors = theme(model_.settings.theme);
    // green: data arrives; amber: the other end is there and data is missing; red: there is nobody at the other end
    const bool usb = model_.settings.source == Source::Usb;
    const bool missing = model_.why == LinkWhy::Waiting || (usb && model_.linked && model_.why != LinkWhy::None);
    const std::uint32_t tone = missing ? colors.warning : (model_.linked ? colors.ok : colors.danger);
    // without a time that can be trusted no time is written, only the sign of it
    const std::string now = clock_words(model_.clock_minute);
    lv_obj_t* time = lv_obj_get_child(clock_button_, 0);
    lv_label_set_text(time, now.empty() ? LV_SYMBOL_REFRESH : now.c_str());
    lv_obj_set_style_text_font(time, now.empty() ? &lv_font_montserrat_32 : &synwave_font_latin_m, 0);
    lv_obj_set_style_text_color(time, lv_color_hex(now.empty() ? colors.warning : colors.text), 0);
    if (!now.empty() && !model_.clock.synced) {
        lv_obj_remove_flag(clock_mark_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(clock_mark_, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_t* link_icon = lv_obj_get_child(link_button_, 0);
    lv_label_set_text(link_icon, usb ? LV_SYMBOL_USB : LV_SYMBOL_WIFI);
    lv_obj_set_style_text_color(link_icon, lv_color_hex(tone), 0);
    lv_obj_set_style_border_color(link_button_, lv_color_hex(tone), 0);
    // filled once the RF is said to be silenced
    const bool silenced = model_.state == EquipmentState::RfMuted || model_.mute == NetMute::Confirmed;
    lv_obj_set_style_bg_color(mute_bar_, lv_color_hex(silenced ? colors.warning : colors.surface), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(mute_bar_, 0), lv_color_hex(silenced ? colors.background : colors.text), 0);
    lv_obj_set_style_border_color(mute_bar_, lv_color_hex(silenced || model_.mute == NetMute::Pending ? colors.warning : colors.accent), 0);
    const auto state = state_of(model_.state, colors);
    lv_label_set_text(state_label_, tr(as_int(state.first)));
    lv_label_set_text(state_dot_, state_symbol(model_.state));
    lv_obj_set_style_text_color(state_dot_, lv_color_hex(state.second), 0);
    lv_obj_set_style_border_color(state_chip_, lv_color_hex(state.second), 0);
    // without permission to stop there is no button for it here; the transmitter page says so
    if (model_.can_stop) {
        lv_obj_remove_flag(stop_bar_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(stop_bar_, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_update_layout(mute_bar_);
    lv_obj_align_to(stop_bar_, mute_bar_, LV_ALIGN_OUT_LEFT_MID, -14, 0);
    const int taken = 12 + kClock + 14 + lv_obj_get_width(mute_bar_) + (model_.can_stop ? 14 + lv_obj_get_width(stop_bar_) : 0);
    lv_obj_align(link_button_, LV_ALIGN_RIGHT_MID, -(taken + 20), 0);
    lv_obj_update_layout(link_button_);
    lv_obj_align_to(simulated_badge_, link_button_, LV_ALIGN_OUT_LEFT_MID, -14, 0);
    const Model& m = model_;
    if (data_simulated(m.detail, m.power, m.history, m.analyzer, m.ews, m.preflight, m.level.get(), &m.processor, &m.audio)) {
        lv_obj_remove_flag(simulated_badge_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(simulated_badge_, LV_OBJ_FLAG_HIDDEN);
    }
    if (model_.can_mute) {
        lv_obj_remove_state(mute_bar_, LV_STATE_DISABLED);
    } else {
        lv_obj_add_state(mute_bar_, LV_STATE_DISABLED);
    }
}

namespace {

std::string shape_of(const FactoryProfile* profile) { return profile == nullptr ? std::string() : to_json(*profile); }

}  // namespace

std::string Ui::page_key() const {
    const Model& m = model_;
    std::string key = std::to_string(static_cast<int>(page_));
    const auto add = [&key](const std::string& part) { key += '|' + part; };
    add(std::to_string(static_cast<int>(m.why)) + m.why_detail);
    switch (page_) {
        case Page::Processor:
            add(processor_key());
            break;
        case Page::Audio:
            add(audio_key());
            break;
        case Page::Signal:
            add(shape_of(m.profile.get()) + std::to_string(m.modes) + std::to_string(m.settings.menu_all) +
                std::to_string(static_cast<int>(m.state)) +
                std::to_string(m.linked));
            add(std::to_string(m.server_set) + std::to_string(m.detail.valid) + std::to_string(m.detail.simulated));
            add(std::to_string(m.detail.rds2_on));
            for (const OutputItem& item : m.detail.outputs) {
                add(std::to_string(item.fm) + std::to_string(item.enabled));
            }
            break;
        case Page::Rf:
        case Page::Maintenance:
            add(std::to_string(m.modes) + std::to_string(m.settings.menu_all) + shape_of(m.profile.get()));
            break;
        case Page::About:
            add(shape_of(m.profile.get()) + (m.profile == nullptr ? std::string() : m.profile->power_model.id + m.profile->dac_module));
            add(m.version + std::to_string(m.server_set) + std::to_string(m.detail.valid) + std::to_string(m.uptime_s / 60));
            add(m.detail.health + m.detail.server_version + m.settings.server_url +
                std::to_string(static_cast<int>(m.settings.source)));
            break;
        case Page::Status:
            add(shape_of(m.profile.get()) + std::to_string(m.modes) + std::to_string(m.settings.menu_all) +
                std::to_string(status_all_));
            add(std::to_string(static_cast<int>(m.state)) + std::to_string(static_cast<int>(m.mute)));
            add(std::to_string(m.linked) + std::to_string(m.can_mute) + std::to_string(static_cast<int>(m.settings.source)));
            add(std::to_string(m.server_set) + std::to_string(m.audit_only) + std::to_string(m.detail.valid));
            add(std::to_string(m.stop_failed) + std::to_string(m.detail.simulated));
            break;
        case Page::Network:
            add(m.wifi_address);
            add(m.cable_text);
            add(m.settings.wifi_ssid);
            add(std::to_string(m.scanning) + std::to_string(server_tab_));
            for (const Network& n : m.networks) {
                add(n.ssid);
            }
            add(m.settings.server_url);
            add(std::to_string(m.token_saved) + std::to_string(m.settings.allow_plain_http) +
                std::to_string(static_cast<int>(m.settings.source)) + std::to_string(m.code_set));
            add(std::to_string(static_cast<int>(m.pairing)) + m.pair_fingerprint + m.settings.cert_sha256);
            break;
        case Page::Update:
            add(std::to_string(static_cast<int>(m.update)) + std::to_string(m.settings.update_github) +
                std::to_string(m.settings.update_package));
            add(m.update_version + m.update_reason + m.receive_code);
            add(std::to_string(m.update_percent));
            add(std::to_string(m.code_set) + std::to_string(m.state == EquipmentState::Transmitting));
            add(m.wifi_address);
            break;
        case Page::System:
            add(std::to_string(m.uptime_s / 60) + "," + std::to_string(m.free_kb / 256));
            add(std::to_string(m.dropped_frames));
            add(std::to_string(m.code_set) + std::to_string(m.can_restart) + std::to_string(m.server_set) +
                std::to_string(m.detail.valid) + std::to_string(m.detail.simulated) + std::to_string(m.audit_only));
            add(m.detail.health + std::to_string(m.detail.generation) + m.detail.server_version);
            add(m.user + std::to_string(static_cast<int>(m.account)) + std::to_string(m.can_sign_in));
            add(std::to_string(m.pin_mode) + std::to_string(m.idle_s));
            break;
        case Page::Settings:
            for (int i = 0; i < kEditings; ++i) {
                add(std::to_string(editing(m.settings, static_cast<Editing>(i))));
            }
            add(std::to_string(m.code_set) + std::to_string(m.settings.ews_screen) + std::to_string(m.settings.menu_all));
            add(std::to_string(m.settings.card_enabled) + std::to_string(m.settings.card_passwords) + std::to_string(m.card.serial) +
                std::to_string(m.card.busy));
            break;
        case Page::Rds:
        case Page::Level: {
            // what there is to change and what may be changed: the page is drawn again only when one of these moves
            add(std::to_string(rds_tab_) + std::to_string(m.server_set) + std::to_string(m.audit_only) +
                std::to_string(m.detail.valid) + std::to_string(m.detail.simulated));
            add(std::to_string(m.may_change) + std::to_string(m.may_configure) + std::to_string(m.code_set) + m.user +
                std::to_string(m.pin_mode));
            add(std::to_string(editing(m.settings, Editing::Rds)) + std::to_string(editing(m.settings, Editing::Level)) +
                std::to_string(editing(m.settings, Editing::Timetable)));
            add(std::to_string(static_cast<int>(m.edit_write)) + m.edit_answer.detail +
                std::to_string(static_cast<int>(m.write)) + m.write_why);
            if (m.rds) {
                add(std::to_string(m.rds->loaded) + std::to_string(m.rds->revision) + m.rds->on_ps + m.rds->on_rt +
                    m.rds->preset + std::to_string(m.rds->encoder_connected));
            }
            if (m.sources) {
                add(std::to_string(m.sources->loaded) + std::to_string(m.sources->revision));
                for (const edit::SourceRow& source : m.sources->rows) {
                    add(source.status + source.error + source.ps + source.radiotext);
                }
            }
            if (m.level) {
                add(std::to_string(m.level->loaded) + std::to_string(m.level->revision) +
                    std::to_string(m.level->level.value_or(999)) + "," + std::to_string(m.level->configured.value_or(999)) + "," +
                    std::to_string(m.level->limit.value_or(999)) + std::to_string(m.level->simulated));
            }
            const SettingsView& e = m.detail.equipment;
            add(std::to_string(e.valid) + std::to_string(e.rf_off));
            break;
        }
        case Page::History: {
            const HistoryView& h = m.history;
            add(std::to_string(history_quantity_) + "," + std::to_string(history_span_));
            add(std::to_string(m.server_set) + std::to_string(m.audit_only) + std::to_string(m.detail.valid) +
                std::to_string(m.detail.simulated));
            add(h.of.metric + std::to_string(h.of.span_s) + std::to_string(h.loaded) + std::to_string(h.any));
            add(h.from + h.to + std::to_string(h.values.size()) + std::to_string(h.low) + std::to_string(h.high));
            break;
        }
        case Page::Setup:
            add(std::to_string(m.settings.setup_step) + std::to_string(m.code_set) + std::to_string(m.server_set));
            add(m.wifi_address + m.cable_text + m.settings.wifi_ssid + m.settings.server_url + m.settings.cert_sha256);
            add(std::to_string(m.scanning) + std::to_string(m.token_saved) + std::to_string(static_cast<int>(m.pairing)) +
                m.pair_fingerprint + std::to_string(static_cast<int>(m.settings.source)) +
                std::to_string(m.settings.allow_plain_http));
            add(std::to_string(static_cast<int>(m.state)) + std::to_string(m.linked) + std::to_string(m.detail.valid) +
                std::to_string(m.detail.active_alarms));
            for (const Network& n : m.networks) {
                add(n.ssid);
            }
            for (const std::string& blocker : m.detail.blockers) {
                add(blocker);
            }
            break;
        case Page::Config: {
            const SettingsView& e = m.detail.equipment;
            add(shape_of(m.profile.get()) + std::to_string(m.settings.menu_all));
            add(std::to_string(m.server_set) + std::to_string(m.audit_only) + std::to_string(m.detail.valid) +
                std::to_string(m.detail.simulated));
            add(std::to_string(config_group_) + "," + std::to_string(config_channel_) + "," + std::to_string(config_quantity_));
            add(std::to_string(e.valid) + std::to_string(e.rf_off) + std::to_string(e.can_rollback) +
                std::to_string(e.history_space.valid) +
                std::to_string(m.may_configure) + std::to_string(m.may_programme) + std::to_string(m.code_set));
            add(std::to_string(static_cast<int>(m.write)) + m.write_why + m.user + std::to_string(m.pin_mode));
            break;
        }
        case Page::Power:
            add(std::to_string(m.power.valid) + m.power.level + m.power.configured + m.power.target + m.power.ceiling +
                std::to_string(static_cast<int>(m.power.reason)) + std::to_string(m.power.ramping) +
                std::to_string(m.power.timetable_on) + std::to_string(m.power.simulated) + m.power.clock);
            [[fallthrough]];
        case Page::Outputs:
            add(std::to_string(m.may_configure) + std::to_string(m.may_programme) + std::to_string(static_cast<int>(m.write)) +
                std::to_string(m.detail.equipment.valid) + std::to_string(m.detail.equipment.rf_off) +
                std::to_string(editing(m.settings, Editing::Equipment)));
            for (const OutputItem& item : m.detail.outputs) {
                add(std::to_string(item.fm) + std::to_string(item.channel) + std::to_string(item.enabled) + std::to_string(item.hardware) +
                    item.frequency + item.name + item.deviation + item.block + item.services + item.capacity + item.chain);
            }
            [[fallthrough]];
        case Page::Transmitter:
        case Page::Fm:
        case Page::Dab:
        case Page::Stations:
        case Page::Alarms: {
            const Details& d = m.detail;
            add(std::to_string(m.modes) + std::to_string(m.settings.menu_all) + shape_of(m.profile.get()));
            add(std::to_string(inputs_tab_) + std::to_string(static_cast<int>(m.list_state)) + std::to_string(m.list_usb));
            add(std::to_string(m.list.offset) + "/" + std::to_string(m.list.total));
            add(std::to_string(m.may_programme) + std::to_string(m.code_set) + m.user + std::to_string(static_cast<int>(m.write)));
            for (const ListRow& row : m.list.rows) {
                add(row.id + row.title + row.text + row.state + row.chosen + std::to_string(row.level));
            }
            // the analyzer: what there is to show; its figures and trace are written live
            add(std::to_string(m.analyzer.loaded) + std::to_string(m.analyzer.enabled) + m.analyzer.link +
                std::to_string(m.analyzer.has_reading) + std::to_string(m.analyzer.stale) + std::to_string(m.analyzer.simulated) +
                std::to_string(m.analyzer.dab) + m.analyzer.status + m.analyzer.span + std::to_string(m.analyzer.spectrum.size()) + std::to_string(m.analyzer.waterfall.rows == 0) +
                std::to_string(m.analyzer.waterfall.simulated) + std::to_string(m.analyzer.waterfall.too_large));
            const Tuning& t = m.analyzer.tuning;
            add(std::to_string(t.known) + std::to_string(t.tunable) + std::to_string(t.frequency_hz) + "," +
                std::to_string(t.sample_rate_hz) + "," + std::to_string(t.gain_db) + "," + std::to_string(t.spans_hz.size()) +
                std::to_string(static_cast<int>(m.tune_write)) + std::to_string(m.may_change) + std::to_string(tune_hz_.value_or(0)) +
                "," + std::to_string(tune_span_.value_or(0)) + "," + std::to_string(tune_gain_.value_or(0)));
            // the streaming stations: what there is; their levels are written live
            const StreamsView& s = m.streams;
            add(std::to_string(streams_tab_) + std::to_string(s.loaded) + std::to_string(s.enabled) + s.block + s.ensemble + s.chain +
                std::to_string(s.used_cu) + "/" + std::to_string(s.total_cu) + std::to_string(s.output) + s.setup + std::to_string(s.modified) + s.eid +
                s.ecc + (s.leveller ? *s.leveller : "-") + std::to_string(s.leveller_synwave) + std::to_string(s.leveller_loudnorm) +
                std::to_string(static_cast<int>(m.streams_write)) + m.streams_code + std::to_string(m.may_change) + std::to_string(editing(m.settings, Editing::Multiplex)) + m.user);
            add(std::to_string(m.pin_mode) + std::to_string(s.switches.network) + (s.network ? net_literal(*s.network, true) : std::string()));
            const ChainNetworkView& chain = m.chain_network;
            add(std::to_string(chain.loaded) + std::to_string(chain.enabled) + std::to_string(chain.can_apply) + std::to_string(chain.takes_network) +
                chain.state + chain.detail + (chain.in_use ? net_literal(*chain.in_use, true) : std::string()) +
                std::to_string(static_cast<int>(m.chain_write)) + std::to_string(editing(m.settings, Editing::ChainNetwork)));
            for (const SavedMultiplex& item : s.saved) {
                add(item.name + std::to_string(item.used_cu));
            }
            for (const StationAlarm& alarm : s.alarms) {
                add(alarm.code);
            }
            for (const StreamStation& station : s.stations) {
                add(std::to_string(station.id) + station.name + station.on_air + station.title + std::to_string(station.enabled) +
                    station.codec + std::to_string(station.bitrate) + std::to_string(station.protection) + station.external_encoder + station.encoder_in_use + station.tls + station.leveller + "," + station.leveller_in_use);
                for (const StationAlarm& alarm : station.alarms) {
                    add(alarm.code + std::to_string(alarm.critical));
                }
            }
            for (const WaveCard& card : m.analyzer.cards) {
                add(std::to_string(static_cast<int>(card.title)) + std::to_string(card.lines.size()));
            }
            const Notices& n = m.notices;
            add(std::to_string(n.programme) + std::to_string(n.rds) + std::to_string(n.encoder_connected) + n.override_by +
                n.override_until + n.next_change);
            add(n.preset + std::to_string(static_cast<int>(n.preset_reason)) + n.clock);
            for (const auto* list : {&n.skipped, &n.traffic, &n.altered, &n.scheduled, &n.sourced, &n.unsupported}) {
                add(std::to_string(list->size()));
                for (const std::string& item : *list) {
                    add(item);
                }
            }
            add(std::to_string(power_part_) + std::to_string(fm_tab_) + std::to_string(dab_tab_) + std::to_string(channel_));
            add(std::to_string(m.rds_profile));
            add(std::to_string(m.settings.ews_screen) + std::to_string(m.ews.loaded) + std::to_string(m.ews.offered) +
                std::to_string(m.ews.active) + m.ews.until + m.ews.actor + std::to_string(static_cast<int>(m.ews_write)) + m.ews_why);
            add(std::to_string(m.preflight.loaded) + std::to_string(m.preflight.ready));
            for (const PreflightCheck& check : m.preflight.checks) {
                add(check.id + check.result);
            }
            const ReceptionView& rx = m.reception;
            add(std::to_string(rx.enabled) + rx.link + rx.status + rx.ensemble + std::to_string(rx.control) + std::to_string(rx.multicast) +
                std::to_string(rx.announce) + std::to_string(rx.read_labels) + std::to_string(rx.pcm));
            for (const ReceivedService& service : rx.services) {
                add(service.sid + service.label + service.what + std::to_string(service.selected) + std::to_string(service.sending) + service.problem);
            }
            add(std::to_string(m.calibration.loaded) + std::to_string(m.calibration.enabled) + m.calibration.profile);
            for (const std::string& profile : m.calibration.profiles) {
                add(profile);
            }
            for (const ProgramState& program : m.programs.units) {
                add(program.unit + std::to_string(program.running) + std::to_string(static_cast<int>(program.memory_mb)) +
                    std::to_string(static_cast<int>(program.cpu_percent)));
            }
            // the parts of the analyzer tab are drawn when the page is built: what they show is what redraws it
            add(std::to_string(rf_part_) + std::to_string(m.settings.analyzer_screens) + std::to_string(editing(m.settings, Editing::Analyzer)) +
                std::to_string(m.may_configure));
            if ((page_ == Page::Fm && fm_tab_ == 3) || (page_ == Page::Dab && dab_tab_ == 3)) {
                add(rf_key(m.analyzer, rf_part_));
            }
            // which channels, cards and lines there are; what they say is written live
            const auto shape = [&add](const std::vector<WaveCard>& cards) {
                for (const WaveCard& card : cards) {
                    add(card.of + std::to_string(card.lines.size()));
                }
            };
            for (const FmChannel& c : d.fm) {
                add(std::to_string(c.number) + std::to_string(c.spectrum.empty()));
                shape(fm_tab_ == 0 ? c.signal : (fm_tab_ == 1 ? c.audio : c.rds));
            }
            for (const DabChannel& c : d.dab) {
                add(std::to_string(c.number));
                shape(dab_tab_ == 0 ? c.multiplex : (dab_tab_ == 1 ? c.services : c.outputs));
            }
            add(std::to_string(m.server_set) + std::to_string(m.audit_only) + std::to_string(d.valid) + std::to_string(d.simulated));
            add(d.tx_state + d.rf + d.transmit + d.mute_status);
            add(d.unit_state + d.order_kind + d.order_status + d.order_detail);
            add(std::to_string(m.can_stop) + std::to_string(m.stop_failed));
            add(std::to_string(m.can_renew) + std::to_string(static_cast<int>(m.renew_note)));
            add(std::to_string(m.pin_mode) + std::to_string(m.air_on) + std::to_string(m.may_air) + std::to_string(m.may_ack) +
                std::to_string(m.may_clear) + std::to_string(static_cast<int>(m.order)) + m.order_why);
            add(d.arm.id + d.arm.destination + std::to_string(d.boot_id.empty()) + std::to_string(d.generation < 0));
            for (const std::string& warning : d.arm.warnings) {
                add(warning);
            }
            add(std::to_string(static_cast<int>(d.local_lock)) + std::to_string(d.holdover.empty()));
            add(std::to_string(static_cast<int>(d.command_mute)) + std::to_string(static_cast<int>(d.rf_permit)) +
                std::to_string(static_cast<int>(d.rf_silent)) + std::to_string(d.total_alarms));
            for (const std::string& blocker : d.blockers) {
                add(blocker);
            }
            for (const Reading& r : d.readings) {
                add(r.id + r.instance);
            }
            for (const AlarmRow& a : d.alarms) {
                add(a.code + a.severity + a.updated + a.acknowledged_by + std::to_string(a.active) + std::to_string(a.latched));
            }
            break;
        }
    }
    return key;
}

void Ui::update(const Model& model) {
    const bool redraw = model.settings.language != model_.settings.language || model.settings.theme != model_.settings.theme;
    const bool other_source = model.server_set != model_.server_set;
    model_ = model;
    if (other_source) {
        open_list(0);  // the list is now answered by the server, or no longer
    }
    if (redraw) {
        rebuild();
        return;
    }
    show_link();
    sample_trend();
    offer_setup();
    card_changed();
    // never under a person who is typing
    const bool typing = keyboard_ != nullptr && !lv_obj_has_flag(keyboard_, LV_OBJ_FLAG_HIDDEN);
    refresh_live();
    phone_refresh();
    clock_refresh();
    // nor under a question: its buttons belong to the page
    if (!typing && !holding_ && dialog_ == nullptr && page_key() != key_) {
        build_page();
    }
}

// The setup assistant opens by itself once, when the server says the equipment was never set up, and only from the first
// page with nothing open on it.
void Ui::offer_setup() {
    if (model_.commissioned != 0 || model_.settings.setup_offered || page_ != Page::Status || dialog_ != nullptr) {
        return;
    }
    model_.settings.setup_offered = true;
    if (actions_.set_setup_offered) {
        actions_.set_setup_offered();
    }
    show(Page::Setup);
}

void Ui::build_page() {
    const Palette& colors = theme(model_.settings.theme);
    const std::int32_t scrolled = key_.empty() || key_.substr(0, 1) != std::to_string(static_cast<int>(page_))
                                      ? 0
                                      : lv_obj_get_scroll_y(content_);
    free_handlers(handlers_);
    live_.clear();
    lv_obj_clean(content_);
    // the sound is heard only on its page: leaving it stops it
    if (page_ != Page::Audio && !model_.listen.source.empty() && actions_.listen) {
        actions_.listen("", "");
    }
    url_field_ = nullptr;
    token_field_ = nullptr;
    http_switch_ = nullptr;
    card_pass_ = nullptr;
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
        case Page::Transmitter: build_transmitter(); break;
        case Page::Power: build_power(); break;
        case Page::Fm: build_fm(); break;
        case Page::Dab: build_dab(); break;
        case Page::Config: build_config(); break;
        case Page::Outputs: build_outputs(); break;
        case Page::Processor: build_processor(); break;
        case Page::Audio: build_audio(); break;
        case Page::Alarms: build_alarms(); break;
        case Page::Network: build_network(); break;
        case Page::System: build_system(); break;
        case Page::Update: build_update(); break;
        case Page::Settings: build_settings(); break;
        case Page::Stations: build_stations(); break;
        case Page::Setup: build_setup(); break;
        case Page::History: build_history(); break;
        case Page::Rds: build_rds(); break;
        case Page::Level: build_level(); break;
        case Page::Signal: build_signal(); break;
        case Page::Rf:
        case Page::Maintenance: build_group(page_); break;
        case Page::About: build_about(); break;
    }
    if (page_ != Page::Status) {
        lv_obj_set_style_pad_bottom(content_, 36, 0);  // room for the notice of the corner
    }
    key_ = page_key();
    lv_obj_update_layout(content_);
    lv_obj_scroll_to_y(content_, scrolled, LV_ANIM_OFF);
}

void Ui::live(lv_obj_t* object, std::function<std::pair<std::string, std::uint32_t>()> read) {
    live_.push_back([object, read = std::move(read)] {
        const auto now = read();
        // LVGL draws again whatever is set, so only what changed is set
        if (now.first != lv_label_get_text(object)) {
            lv_label_set_text(object, now.first.c_str());
        }
        lv_obj_set_style_text_color(object, lv_color_hex(now.second), 0);
    });
    live_.back()();
}

void Ui::refresh_live() {
    for (const auto& write : live_) {
        write();
    }
    for (const auto& write : dialog_live_) {
        write();
    }
}

void Ui::build_network() {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* tabs = row(content_);
    for (const bool server : {false, true}) {
        const bool here = server_tab_ == server;
        button(tabs, tr(as_int(server ? Text::nav_server : Text::tab_wifi)), [this, server] { show_server(server); },
               here ? colors.accent : colors.surface, here ? colors.on_accent : colors.text);
    }
    if (server_tab_) {
        build_server();
    } else {
        build_wifi();
    }
}

void Ui::build_wifi() {
    const Palette& colors = theme(model_.settings.theme);
    const std::string saved = model_.settings.wifi_ssid.empty() ? std::string(tr(as_int(Text::wifi_none)))
                                                                : model_.settings.wifi_ssid;
    label(content_, "Wi-Fi: " + saved + (model_.wifi_address.empty() ? "" : "  -  " + model_.wifi_address), 1, colors.text);
    if (!model_.cable_text.empty()) {  // a build with the cable network (CONFIG_SYNWAVE_ETHERNET, off as shipped)
        label(content_, std::string(tr(as_int(Text::cable))) + ": " + model_.cable_text, 0, colors.muted);
    }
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
    // a certificate waiting to be compared has the page to itself, with its two answers in sight
    const bool usb = model_.settings.source == Source::Usb;
    // the words of the icon on the bar
    if (model_.pairing != PairPhase::Found || usb) {
        label(content_,
              std::string(tr(as_int(usb ? Text::src_usb : Text::src_net))) + ": " + tr(as_int(model_.linked ? Text::link_ok : Text::link_none)),
              1, model_.linked ? colors.ok : colors.warning);
    }
    if (!usb && model_.pairing == PairPhase::Found && is_https(model_.settings.server_url)) {
        build_pairing();
        return;
    }
    // what stands between the screen and the server, said where it is set up
    if (model_.why != LinkWhy::None) {
        lv_obj_t* link = card(tr(as_int(Text::why_title)), colors.warning);
        lv_obj_t* why = label(link, why_words(), 0, colors.text);
        lv_label_set_long_mode(why, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(why, LV_PCT(100));
    }
    label(content_, tr(as_int(Text::data_source)), 1, colors.text);
    lv_obj_t* sources = row(content_);
    for (const Source source : {Source::Usb, Source::Network}) {
        const bool here = model_.settings.source == source;
        button(sources, tr(as_int(source == Source::Usb ? Text::src_usb : Text::src_net)),
               [this, source] { actions_.set_source(source); }, here ? colors.accent : colors.surface,
               here ? colors.on_accent : colors.text);
    }
    if (usb) {
        lv_obj_t* none = label(content_, tr(as_int(Text::usb_no_address)), 0, colors.muted);
        lv_label_set_long_mode(none, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(none, LV_PCT(100));
        return;
    }
    label(content_, tr(as_int(Text::server_url)), 0, colors.muted);
    url_field_ = field(content_, model_.settings.server_url, false, kMaxServerUrl);
    lv_textarea_set_placeholder_text(url_field_, "synwave.local");
    label(content_, std::string(tr(as_int(Text::token))) + (model_.token_saved ? " - " + std::string(tr(as_int(Text::token_saved))) : ""),
          0, colors.muted);
    lv_obj_t* line = row(content_);
    token_field_ = field(line, "", true, kMaxToken);
    button(
        line, tr(as_int(Text::save)),
        [this] {
            const std::string url = complete_url(lv_textarea_get_text(url_field_));
            const std::string token = lv_textarea_get_text(token_field_);
            if ((!url.empty() && !valid_server_url(url)) || (!token.empty() && !valid_token(token))) {
                note(tr(as_int(Text::bad_value)), theme(model_.settings.theme).danger);
                return;
            }
            if (plain_http_outside(url)) {
                note(tr(as_int(Text::http_local)), theme(model_.settings.theme).danger);
                return;
            }
            actions_.set_server(url, token);
        },
        colors.accent, colors.on_accent);
    build_pairing();
    // switching plain HTTP on sends the token in clear: it needs the code and a question; switching it off does not
    http_switch_ = toggle(content_, tr(as_int(Text::allow_http)), model_.settings.allow_plain_http, [this](bool on) {
        if (!on) {
            actions_.set_allow_http(false);
            return;
        }
        lv_obj_remove_state(http_switch_, LV_STATE_CHECKED);
        if (model_.code_set) {
            ask_code(Question::PlainHttp);
        } else {
            note(tr(as_int(Text::code_needed)), theme(model_.settings.theme).warning);
        }
    });
}

// Over HTTPS the screen connects only to the certificate a person confirmed here.
void Ui::build_pairing() {
    const Palette& colors = theme(model_.settings.theme);
    const std::string& url = model_.settings.server_url;
    if (!valid_server_url(url) || !is_https(url)) {
        return;
    }
    const auto words = [this](const std::string& value, std::uint32_t color) {
        lv_obj_t* object = label(content_, value, 0, color);
        lv_label_set_long_mode(object, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(object, LV_PCT(100));
    };
    const auto print = [this, &colors](const std::string& fingerprint) {
        lv_obj_t* object = label(content_, pin::shown(fingerprint), 1, colors.text);
        lv_obj_set_style_text_font(object, &synwave_font_latin_m, 0);
    };
    const std::string& pinned = model_.settings.cert_sha256;
    if (model_.pairing == PairPhase::Found) {
        words(tr(as_int(Text::pair_compare)), colors.text);
        print(model_.pair_fingerprint);
        if (!pinned.empty() && pinned != model_.pair_fingerprint) {
            words(tr(as_int(Text::pair_changed)), colors.warning);
        }
        lv_obj_t* answers = row(content_);
        button(answers, tr(as_int(Text::cancel)), [this] { actions_.pair_answer(false); }, colors.border, 0xFFFFFF);
        button(answers, tr(as_int(Text::pair_trust)), [this] { actions_.pair_answer(true); }, colors.accent, colors.on_accent);
        return;
    }
    words(tr(as_int(pinned.empty() ? Text::pair_needed : Text::pair_done)), pinned.empty() ? colors.warning : colors.ok);
    if (!pinned.empty()) {
        print(pinned);
    }
    if (model_.pairing == PairPhase::Failed) {
        words(tr(as_int(Text::pair_failed)), colors.danger);
    }
    lv_obj_t* actions = row(content_);
    lv_obj_t* read = button(actions, tr(as_int(model_.pairing == PairPhase::Reading ? Text::pair_reading : Text::pair_read)),
                            [this] { actions_.pair_read(); }, colors.surface, colors.text);
    if (model_.pairing == PairPhase::Reading) {
        lv_obj_add_state(read, LV_STATE_DISABLED);
    }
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
    all_pages_switch();
    toggle(content_, tr(as_int(Text::set_rf_screens)), model_.settings.analyzer_screens, [this](bool on) {
        if (actions_.set_analyzer_screens) {
            actions_.set_analyzer_screens(on);
        }
    });
    toggle(content_, tr(as_int(Text::set_live_meters)), model_.settings.live_meters, [this](bool on) {
        if (actions_.set_live_meters) {
            actions_.set_live_meters(on);
        }
    });
    // off as shipped; turning it on asks for the technician code where one is set
    toggle(content_, tr(as_int(Text::set_ews)), model_.settings.ews_screen, [this](bool on) {
        if (on && model_.code_set) {
            ask_code(Question::EwsAllow);
        } else if (actions_.set_ews) {
            actions_.set_ews(on);
        }
    });
    build_editing_switches();
    // offered by the computer on the cable; the technician code comes first where one is set
    if (model_.phone.offered) {
        button(content_, phone_text(PhoneText::title, model_.settings.language),
               [this] {
                   if (model_.code_set) {
                       ask_code(Question::Phones);
                   } else {
                       phone_window();
                   }
               },
               colors.surface, colors.text);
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
    build_card();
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
        lv_obj_t* install = button(buttons, tr(as_int(Text::upd_install)), [this] { ask_code(Question::Install); }, colors.accent,
                                   colors.on_accent);
        if (!model_.code_set || model_.state == EquipmentState::Transmitting) {
            lv_obj_add_state(install, LV_STATE_DISABLED);
        }
    }
    code_line(content_);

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

void Ui::code_line(lv_obj_t* parent) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* line = row(parent);
    button(line, tr(as_int(model_.code_set ? Text::code_change : Text::code_set)), [this] { define_code(); },
           page_ == Page::System ? colors.border : colors.surface, page_ == Page::System ? 0xFFFFFF : colors.text);
    if (!model_.code_set) {
        label(line, tr(as_int(page_ == Page::Update ? Text::code_none : Text::code_needed)), 0, colors.muted);
    } else if (page_ == Page::Update && model_.state == EquipmentState::Transmitting) {
        label(line, tr(as_int(Text::upd_on_air)), 0, colors.warning);
    }
}

}  // namespace synwave::hmi
