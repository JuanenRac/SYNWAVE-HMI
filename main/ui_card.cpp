// =============================================================================
// SYNWAVE - main/ui_card.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The microSD card on the settings page: save the settings of the screen, load them, and what a file would change
// before it is applied. The work is done outside (main/app_main.cpp, core/settings_file.hpp).
#include <string>

#include "screen_text.hpp"
#include "themes.hpp"
#include "ui.hpp"

LV_FONT_DECLARE(synwave_font_names);

namespace synwave::hmi {

namespace {

constexpr int kBarHeight = 56;
constexpr int kWidth = 1024;
constexpr int kHeight = 600;

int as_int(Text id) { return static_cast<int>(id); }

Text name_of(card::Key key) {
    switch (key) {
        case card::Key::Language: return Text::language;
        case card::Key::Theme: return Text::theme;
        case card::Key::Brightness: return Text::brightness;
        case card::Key::ServerUrl: return Text::server_url;
        case card::Key::PlainHttp: return Text::allow_http;
        case card::Key::DataSource: return Text::data_source;
        case card::Key::UpdateGithub: return Text::upd_github;
        case card::Key::UpdatePackage: return Text::upd_package;
        case card::Key::EditEquipment: return Text::set_ed_equipment;
        case card::Key::EditRds: return Text::nav_rds;
        case card::Key::EditLevel: return Text::pw_title;
        case card::Key::EditTimetable: return Text::pw_timetable;
        case card::Key::EditMultiplex: return Text::set_ed_multiplex;
        case card::Key::EditNetwork: return Text::set_ed_network;
        case card::Key::EditAnalyzer: return Text::set_ed_analyzer;
        case card::Key::RfScreens: return Text::set_rf_screens;
        case card::Key::LiveMeters: return Text::set_live_meters;
        case card::Key::Ews: return Text::set_ews;
        case card::Key::MenuAll: return Text::menu_all;
        case card::Key::WifiName: break;
    }
    return Text::count;
}

const card::Field* field_of(card::Key key) {
    for (const card::Field& f : card::fields()) {
        if (f.key == key) {
            return &f;
        }
    }
    return nullptr;
}

}  // namespace

void Ui::build_card() {
    const Palette& colors = theme(model_.settings.theme);
    label(content_, tr(as_int(Text::card_title)), 1, colors.text);
    toggle(content_, tr(as_int(Text::card_enabled)), model_.settings.card_enabled, [this](bool on) {
        if (actions_.set_card) {
            actions_.set_card(on);
        }
    });
    if (!model_.settings.card_enabled) {
        return;
    }
    // letting passwords onto a card asks for the technician code where one is set
    toggle(content_, tr(as_int(Text::card_passwords)), model_.settings.card_passwords, [this](bool on) {
        if (on && model_.code_set) {
            ask_code(Question::CardPasswords);
        } else if (actions_.set_card_passwords) {
            actions_.set_card_passwords(on);
        }
    });
    wrapped(content_, tr(as_int(Text::card_never)), colors.muted);
    wrapped(content_, tr(as_int(Text::card_pass)), colors.muted);
    card_pass_ = field(row(content_), "", true, card::kMaxPassphrase);
    lv_obj_t* buttons = row(content_);
    lv_obj_t* out = button(
        buttons, tr(as_int(Text::card_export)),
        [this] {
            if (actions_.card_export && card_pass_ != nullptr) {
                const std::string passphrase = lv_textarea_get_text(card_pass_);
                actions_.card_export(passphrase);
            }
        },
        colors.surface, colors.text);
    lv_obj_t* in = button(
        buttons, tr(as_int(Text::card_import)),
        [this] {
            if (card_pass_ == nullptr) {
                return;
            }
            card_passphrase_ = lv_textarea_get_text(card_pass_);
            // what a file changes reaches the network and the server: the code first, where one is set
            if (model_.code_set) {
                ask_code(Question::CardImport);
            } else if (actions_.card_import) {
                actions_.card_import(card_passphrase_);
                card_passphrase_.clear();
            }
        },
        colors.surface, colors.text);
    if (model_.card.busy) {
        lv_obj_add_state(out, LV_STATE_DISABLED);
        lv_obj_add_state(in, LV_STATE_DISABLED);
        wrapped(content_, tr(as_int(Text::card_working)), colors.text);
    } else if (model_.card.note != Text::count) {
        wrapped(content_, tr(as_int(model_.card.note)), model_.card.failed ? colors.danger : colors.ok);
    }
}

void Ui::card_changed() {
    if (model_.card.serial == card_seen_) {
        return;
    }
    card_seen_ = model_.card.serial;
    if (card_dialog_ != nullptr && dialog_ == card_dialog_) {
        close_dialog();  // what it showed is over
    }
    card_dialog_ = nullptr;
    if (model_.card.preview && page_ == Page::Settings) {
        card_window();
    }
}

void Ui::card_window() {
    close_dialog();
    const Palette& colors = theme(model_.settings.theme);
    const std::shared_ptr<const card::Loaded> loaded = model_.card.preview;
    dialog_ = lv_obj_create(lv_screen_active());
    card_dialog_ = dialog_;
    // the bar on top stays uncovered: stop and mute are never out of reach
    lv_obj_set_size(dialog_, kWidth, kHeight - kBarHeight);
    lv_obj_set_pos(dialog_, 0, kBarHeight);
    lv_obj_set_style_bg_color(dialog_, lv_color_hex(colors.surface), 0);
    lv_obj_set_style_border_color(dialog_, lv_color_hex(colors.accent), 0);
    lv_obj_set_style_border_width(dialog_, 3, 0);
    lv_obj_set_style_pad_all(dialog_, 16, 0);
    lv_obj_remove_flag(dialog_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(label(dialog_, tr(as_int(Text::card_preview)), 1, colors.text), 0, 0);

    lv_obj_t* list = lv_obj_create(dialog_);
    lv_obj_set_pos(list, 0, 44);
    lv_obj_set_size(list, kWidth - 40, 390);
    lv_obj_set_style_bg_color(list, lv_color_hex(colors.background), 0);
    lv_obj_set_style_border_color(list, lv_color_hex(colors.border), 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 8, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    const auto named = [this](card::Key key) {
        return key == card::Key::WifiName ? std::string("Wi-Fi") : std::string(tr(as_int(name_of(key))));
    };
    const auto shown = [this](card::Key key, const std::string& value) -> std::string {
        const card::Field* f = field_of(key);
        if (f != nullptr && f->flag != nullptr) {
            return tr(as_int(value == "1" ? Text::ed_on : Text::ed_off));
        }
        if (key == card::Key::Language) {
            return kLanguageNames[static_cast<std::size_t>(std::stoi(value))];
        }
        if (key == card::Key::Theme) {
            return theme(std::stoi(value)).name;
        }
        if (key == card::Key::DataSource) {
            return tr(as_int(value == "1" ? Text::src_net : Text::src_usb));
        }
        return value.empty() ? std::string("-") : value;
    };
    for (const card::Change& change : loaded->changes) {
        if (change.key == card::Key::Language) {
            // the names of the languages have their own letters
            lv_obj_t* line = row(list);
            label(line, named(change.key) + ":", 0, colors.text);
            lv_obj_set_style_text_font(label(line, shown(change.key, change.before), 0, colors.muted), &synwave_font_names, 0);
            label(line, "->", 0, colors.muted);
            lv_obj_set_style_text_font(label(line, shown(change.key, change.after), 0, colors.text), &synwave_font_names, 0);
            continue;
        }
        wrapped(list, named(change.key) + ":  " + shown(change.key, change.before) + "  ->  " + shown(change.key, change.after), colors.text);
    }
    const auto secret = [this, &colors, list](Text name, card::Secret what) {
        if (what != card::Secret::Same) {
            wrapped(list, std::string(tr(as_int(name))) + ":  " + tr(as_int(what == card::Secret::Taken ? Text::card_taken : Text::card_forgotten)),
                    what == card::Secret::Taken ? colors.text : colors.warning);
        }
    };
    secret(Text::wifi_password, loaded->wifi_password);
    secret(Text::token, loaded->token);
    for (const card::Key key : loaded->kept) {
        wrapped(list, named(key) + ":  " + tr(as_int(Text::card_kept)), colors.warning);
    }
    if (loaded->pair_again) {
        wrapped(list, tr(as_int(Text::card_pair_again)), colors.warning);
    }

    lv_obj_t* cancel = button(
        dialog_, tr(as_int(Text::cancel)),
        [this] {
            close_dialog();
            if (actions_.card_cancel) {
                actions_.card_cancel();
            }
        },
        colors.border, 0xFFFFFF);
    lv_obj_set_pos(cancel, 0, 448);
    lv_obj_t* apply = button(
        dialog_, tr(as_int(Text::card_apply)),
        [this] {
            close_dialog();
            if (actions_.card_apply) {
                actions_.card_apply();
            }
        },
        colors.accent, colors.on_accent);
    lv_obj_align(apply, LV_ALIGN_TOP_RIGHT, 0, 448);
}

}  // namespace synwave::hmi
