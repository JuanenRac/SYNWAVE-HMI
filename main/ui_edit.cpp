// =============================================================================
// SYNWAVE - main/ui_edit.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Changing from the screen what Studio changes of RDS (fields, ways of showing the name, radio texts in turn, saved
// sets by time, data sources) and of the output level (by hand, for a while and by timetable). Every change is one
// thing of the server's own document, asked before it is sent: a person signed in or the technician code, then a
// confirmation. The server checks it and the screen says why it refused. Each area has its switch in Settings.
#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>

#include "logo/rds_logo.hpp"
#include "themes.hpp"
#include "ui.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

constexpr int kTop = 56;
constexpr Text kRdsTabs[] = {Text::ed_tab_data, Text::ed_tab_name, Text::ed_tab_messages, Text::ed_tab_schedule, Text::ed_tab_sources, Text::ed_tab_rds2};
// the carriers of RDS2 beside the one at 57 kHz, as the server plans them
constexpr const char* kRds2Carriers[3] = {"66.5 kHz", "71.25 kHz", "76 kHz"};
constexpr Text kModeNames[] = {Text::ed_mode_static, Text::ed_mode_frames, Text::ed_mode_scroll, Text::ed_mode_words, Text::ed_mode_blocks};
constexpr const char* kModes[] = {"static", "frames", "scroll", "words", "blocks"};
constexpr Text kAlignNames[] = {Text::ed_left, Text::ed_center, Text::ed_right};
constexpr const char* kAligns[] = {"left", "center", "right"};
constexpr Text kDayNames[] = {Text::ed_day1, Text::ed_day2, Text::ed_day3, Text::ed_day4, Text::ed_day5, Text::ed_day6, Text::ed_day7};
constexpr std::size_t kMaxFrames = 32, kMaxMessages = 16, kMaxSlots = 32;  // as the server allows

}  // namespace

// Words of the server and of a station (names, texts) are Latin in every language.
void Ui::data_text(lv_obj_t* object) { lv_obj_set_style_text_font(object, &synwave_font_latin_s, 0); }

lv_obj_t* Ui::wrapped(lv_obj_t* parent, const std::string& value, std::uint32_t color) {
    lv_obj_t* object = label(parent, value, 0, color);
    lv_label_set_long_mode(object, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(object, LV_PCT(100));
    return object;
}

// A button of a row of the editor: at least a finger high, greyed when it cannot be pressed.
lv_obj_t* Ui::edit_button(lv_obj_t* parent, const std::string& words, bool on, std::function<void()> run, bool chosen) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* object = button(parent, words, std::move(run), chosen ? colors.accent : colors.surface,
                              chosen ? colors.on_accent : colors.text);
    lv_obj_set_style_min_height(object, 48, 0);
    if (!chosen) {
        lv_obj_set_style_border_color(object, lv_color_hex(colors.accent), 0);
    }
    if (!on) {
        lv_obj_add_state(object, LV_STATE_DISABLED);
    }
    return object;
}

// A name, its value and, at the end, the buttons the caller adds.
lv_obj_t* Ui::edit_row(lv_obj_t* parent, const std::string& name, const std::string& value, bool is_data) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* holder = row(parent);
    lv_obj_set_flex_flow(holder, LV_FLEX_FLOW_ROW);
    lv_obj_t* said = label(holder, name, 0, colors.muted);
    lv_label_set_long_mode(said, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(said, LV_PCT(32));
    lv_obj_t* shown = label(holder, value.empty() ? std::string("-") : value, is_data ? 1 : 0, colors.text);
    if (is_data) {
        lv_obj_set_style_text_font(shown, &synwave_font_latin_m, 0);
    }
    lv_label_set_long_mode(shown, LV_LABEL_LONG_WRAP);
    lv_obj_set_flex_grow(shown, 1);
    return holder;
}

void Ui::switch_row(lv_obj_t* parent, const std::string& name, bool on, bool may, std::function<void(bool)> change) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* holder = edit_row(parent, name, tr(as_int(on ? Text::ed_on : Text::ed_off)));
    lv_obj_set_style_text_color(lv_obj_get_child(holder, 1), lv_color_hex(on ? colors.ok : colors.muted), 0);
    edit_button(holder, tr(as_int(on ? Text::ed_turn_off : Text::ed_turn_on)), may, [change = std::move(change), on] { change(!on); });
}

bool Ui::may_edit(Editing what) const {
    const bool permitted = what == Editing::Level || what == Editing::Equipment || what == Editing::Analyzer ? model_.may_configure : model_.may_change;
    // a person signed in, or, where the server has no PIN sign in, the technician code
    return permitted && editing(model_.settings, what) && (!model_.user.empty() || (!model_.pin_mode && model_.code_set));
}

// Why nothing can be changed here, when that is so.
void Ui::edit_reason(Editing what) {
    const Palette& colors = theme(model_.settings.theme);
    const bool permitted = what == Editing::Level || what == Editing::Analyzer ? model_.may_configure : model_.may_change;
    if (!editing(model_.settings, what)) {
        wrapped(content_, tr(as_int(Text::ed_off_here)), colors.warning);
    } else if (!permitted) {
        wrapped(content_, tr(as_int(model_.pin_mode && !model_.user.empty() ? Text::ed_r_permission
                                    : model_.pin_mode                      ? Text::sign_to_change
                                                                           : Text::cfg_no_permission)),
                colors.warning);
    } else if (model_.user.empty() && !model_.pin_mode && !model_.code_set) {
        code_line(content_);
    }
}

std::string Ui::refusal_words(const edit::Answer& answer) const {
    Text why = Text::cfg_refused;
    switch (answer.why) {
        case edit::Why::NoAnswer: why = Text::no_answer; break;
        case edit::Why::Stale: why = Text::ed_r_stale; break;
        case edit::Why::AboveLimit: why = Text::ed_r_limit; break;
        case edit::Why::NotAllowed: why = Text::ed_r_permission; break;
        case edit::Why::Value: why = Text::mx_e_value; break;
        case edit::Why::None:
        case edit::Why::Other: break;
    }
    std::string said = tr(as_int(why));
    if (answer.why == edit::Why::AboveLimit && answer.limit) {
        said += " (" + edit::plain(*answer.limit, 1) + " dB)";
    } else if ((answer.why == edit::Why::Value || answer.why == edit::Why::Other) && !answer.detail.empty()) {
        said += ": " + answer.detail;
    }
    return said;
}

void Ui::edit_note() {
    const Palette& colors = theme(model_.settings.theme);
    if (model_.edit_write == WritePhase::Sending) {
        wrapped(content_, tr(as_int(Text::cfg_sending)), colors.text);
    } else if (model_.edit_write == WritePhase::Done) {
        wrapped(content_, tr(as_int(Text::cfg_applied)), colors.ok);
    } else if (model_.edit_write == WritePhase::Refused) {
        wrapped(content_, refusal_words(model_.edit_answer), colors.danger);
    }
}

// The change waits here while the technician code and the confirmation are asked.
void Ui::send_change(edit::Target target, long long revision, const edit::Value& value) {
    pending_change_ = {target, revision, json::write(value)};
    close_dialog();
    protect(Question::Edit);
}

// One value typed in a window of its own.
void Ui::value_window(const std::string& title, const std::string& value, std::size_t limit, bool number,
                      std::function<void(const std::string&)> accept) {
    auto input = std::make_shared<lv_obj_t*>(nullptr);
    lv_obj_t* body = editor_window(title, [input, accept = std::move(accept)] {
        const std::string typed = lv_textarea_get_text(*input);
        accept(typed);
    });
    *input = editor_field(body, 0, title, value, limit, number);
    lv_obj_set_width(*input, 810);
    if (number) {
        lv_textarea_set_accepted_chars(*input, "+-.,0123456789");
    }
    editor_keys(body, *input, number);
}

// ---- RDS ----

void Ui::build_rds() {
    const Palette& colors = theme(model_.settings.theme);
    constexpr Text kProfileNames[kRds2Profile] = {Text::prof_basic, Text::prof_intermediate, Text::prof_advanced, Text::prof_complete};
    lv_obj_t* profiles = row(content_);
    lv_obj_t* symbol = lv_image_create(profiles);
    lv_image_set_src(symbol, logo::rds());
    for (int i = 0; i < kRdsProfileCount; ++i) {
        edit_button(profiles, i == kRds2Profile ? "RDS2" : tr(as_int(kProfileNames[i])), true,
                    [this, i] {
                        model_.rds_profile = i;
                        if (actions_.set_rds_profile) {
                            actions_.set_rds_profile(i);
                        }
                        build_page();
                    },
                    model_.rds_profile == i);
    }
    if (!rds_tab_shown(model_.rds_profile, rds_tab_)) {
        rds_tab_ = 0;
    }
    lv_obj_t* tabs = row(content_);
    for (std::size_t i = 0; i < sizeof kRdsTabs / sizeof kRdsTabs[0]; ++i) {
        if (rds_tab_shown(model_.rds_profile, i)) edit_button(tabs, tr(as_int(kRdsTabs[i])), true, [this, i] { show_rds(i); }, rds_tab_ == i);
    }
    if (!server_page()) {
        return;
    }
    if (!model_.rds || !model_.rds->loaded) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    const std::shared_ptr<const edit::RdsDoc> doc = model_.rds;
    edit_note();
    edit_reason(Editing::Rds);

    lv_obj_t* head = card(tr(as_int(Text::ed_on_air)), colors.accent);
    lv_obj_t* station = label(head, doc->on_ps.empty() ? std::string("-") : doc->on_ps, 1, colors.text);
    lv_obj_set_style_text_font(station, &synwave_font_latin_m, 0);
    data_text(wrapped(head, doc->on_rt, colors.muted));
    if (!doc->preset.empty()) {
        edit_row(head, tr(as_int(Text::ed_presets)), doc->preset, true);
    }
    if (!doc->encoder_connected) {
        wrapped(head, tr(as_int(Text::ed_no_encoder)), colors.muted);
    }

    switch (rds_tab_) {
        case 0: rds_data(doc); break;
        case 1: rds_name(doc); break;
        case 2: rds_messages(doc); break;
        case 3: rds_schedule(doc); break;
        case 4: rds_sources(doc); break;
        default: rds_two(doc); break;
    }
}

// Sends the settings with one change made by `alter`.
void Ui::rds_change(const std::shared_ptr<const edit::RdsDoc>& doc, const std::function<void(edit::Value&)>& alter) {
    edit::Value settings = doc->settings;
    alter(settings);
    send_change(edit::Target::Rds, doc->revision, settings);
}

// A text field of the settings, changed in its window.
void Ui::rds_text(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key, std::size_t limit) {
    const std::string value = edit::string_of(doc->settings, key);
    lv_obj_t* holder = edit_row(parent, tr(as_int(name)), value, true);
    edit_button(holder, tr(as_int(Text::cfg_edit)), may_edit(Editing::Rds), [this, doc, name, key, limit, value] {
        value_window(tr(as_int(name)), value, limit, false, [this, doc, key](const std::string& typed) {
            rds_change(doc, [key, &typed](edit::Value& s) { edit::set(s, key, edit::text(typed)); });
        });
    });
}

void Ui::rds_number(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key) {
    const std::string value = edit::plain(edit::num(doc->settings, key));
    lv_obj_t* holder = edit_row(parent, tr(as_int(name)), value, true);
    edit_button(holder, tr(as_int(Text::cfg_edit)), may_edit(Editing::Rds), [this, doc, name, key, value] {
        value_window(tr(as_int(name)), value, 8, true, [this, doc, key](const std::string& typed) {
            // what is not a number is sent as written, so that the server says what is wrong
            const auto number = edit::typed_number(typed);
            rds_change(doc, [key, &typed, &number](edit::Value& s) { edit::set(s, key, number ? edit::number(*number) : edit::text(typed)); });
        });
    });
}

void Ui::rds_flag(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key) {
    switch_row(parent, tr(as_int(name)), edit::flag(doc->settings, key), may_edit(Editing::Rds), [this, doc, key](bool on) {
        rds_change(doc, [key, on](edit::Value& s) { edit::set(s, key, edit::boolean(on)); });
    });
}

// One of the switches of the features of RDS.
void Ui::rds_feature(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key, bool without) {
    switch_row(parent, tr(as_int(name)), edit::switched(doc->settings, key, without), may_edit(Editing::Rds), [this, doc, key](bool on) {
        rds_change(doc, [key, on](edit::Value& s) { edit::set(edit::child(s, "switches", edit::Kind::Object), key, edit::boolean(on)); });
    });
}

void Ui::rds_data(const std::shared_ptr<const edit::RdsDoc>& doc) {
    lv_obj_t* box = card("", theme(model_.settings.theme).border);
    rds_flag(box, doc, Text::ed_rds_on, "enabled");
    rds_text(box, doc, Text::ed_pi, "pi", 4);
    rds_text(box, doc, Text::ed_ps, "ps", 8);
    rds_text(box, doc, Text::ed_rt, "radiotext", 64);
    rds_number(box, doc, Text::ed_pty, "pty");
    rds_flag(box, doc, Text::ed_tp, "tp");
    rds_flag(box, doc, Text::ed_ms, "music");
    rds_flag(box, doc, Text::ed_ct, "clock_time");
}

// The plan of the RDS2 carriers: set and shown, sent to no encoder. The server holds the limits.
void Ui::rds_two(const std::shared_ptr<const edit::RdsDoc>& doc) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = card(tr(as_int(Text::ed_tab_rds2)), colors.border);
    wrapped(box, tr(as_int(Text::ed_rds2_note)), colors.muted);
    const edit::Value* plan = doc->settings.find("rds2");
    if (plan == nullptr) {
        wrapped(box, tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    switch_row(box, tr(as_int(Text::ed_rds2_on)), edit::flag(*plan, "on"), may_edit(Editing::Rds), [this, doc](bool on) {
        rds_change(doc, [on](edit::Value& s) { edit::set(edit::child(s, "rds2", edit::Kind::Object), "on", edit::boolean(on)); });
    });
    label(box, tr(as_int(Text::ed_rds2_level)), 0, colors.muted);
    const std::vector<edit::Value>& levels = edit::list(*plan, "levels_khz");
    for (std::size_t i = 0; i < levels.size() && i < 3; ++i) {
        const std::string value = edit::plain(levels[i].number, 1);
        lv_obj_t* holder = edit_row(box, kRds2Carriers[i], value, true);
        edit_button(holder, tr(as_int(Text::cfg_edit)), may_edit(Editing::Rds), [this, doc, i, value] {
            value_window(kRds2Carriers[i], value, 4, true, [this, doc, i](const std::string& typed) {
                const auto number = edit::typed_number(typed);
                rds_change(doc, [i, &typed, &number](edit::Value& s) {
                    edit::Value& list = edit::child(edit::child(s, "rds2", edit::Kind::Object), "levels_khz", edit::Kind::Array);
                    if (i < list.items.size()) list.items[i] = number ? edit::number(*number) : edit::text(typed);
                });
            });
        });
    }
}

void Ui::rds_name(const std::shared_ptr<const edit::RdsDoc>& doc) {
    const Palette& colors = theme(model_.settings.theme);
    const bool may = may_edit(Editing::Rds);
    const edit::Value& s = doc->settings;
    lv_obj_t* box = card(tr(as_int(Text::ed_ps_mode)), colors.border);
    if (doc->cannot_send("ps_modes")) {
        wrapped(box, tr(as_int(Text::ed_not_sent)), colors.warning);
    }
    rds_feature(box, doc, Text::ed_ps_modes_on, "ps_modes", true);
    const auto choose = [this, doc, may](lv_obj_t* parent, const char* key, const char* const* values, const Text* names, std::size_t count) {
        const std::string now = edit::string_of(doc->settings, key);
        lv_obj_t* line = row(parent);
        for (std::size_t i = 0; i < count; ++i) {
            const char* value = values[i];
            edit_button(line, tr(as_int(names[i])), may, [this, doc, key, value] {
                rds_change(doc, [key, value](edit::Value& settings) { edit::set(settings, key, edit::text(value)); });
            }, now == value);
        }
    };
    choose(box, "ps_mode", kModes, kModeNames, 5);
    label(box, tr(as_int(Text::ed_align)), 0, colors.muted);
    choose(box, "ps_align", kAligns, kAlignNames, 3);
    rds_text(box, doc, Text::ed_long_name, "ps_text", 128);
    rds_number(box, doc, Text::ed_step, "ps_step");
    rds_number(box, doc, Text::ed_seconds, "ps_seconds");

    lv_obj_t* frames = card(tr(as_int(Text::ed_frames)), colors.border);
    const std::vector<edit::Value>& items = edit::list(s, "ps_frames");
    for (std::size_t i = 0; i < items.size(); ++i) {
        const edit::Value& item = items[i];
        const bool on = edit::flag(item, "enabled", true);
        lv_obj_t* line = edit_row(frames,
                                  edit::plain(edit::num(item, "seconds"), 1) + " s  x" + edit::plain(edit::num(item, "repeats")),
                                  edit::string_of(item, "text"), true);
        if (!on) {
            lv_obj_set_style_text_color(lv_obj_get_child(line, 1), lv_color_hex(colors.muted), 0);
        }
        edit_button(line, tr(as_int(on ? Text::ed_turn_off : Text::ed_turn_on)), may, [this, doc, i, on] {
            rds_change(doc, [i, on](edit::Value& settings) {
                edit::set(edit::child(settings, "ps_frames", edit::Kind::Array).items[i], "enabled", edit::boolean(!on));
            });
        });
        edit_button(line, tr(as_int(Text::cfg_edit)), may, [this, doc, i] { frame_window(doc, i); });
        edit_button(line, tr(as_int(Text::ed_delete)), may, [this, doc, i] {
            rds_change(doc, [i](edit::Value& settings) { edit::remove_item(settings, "ps_frames", i); });
        });
    }
    const std::size_t count = items.size();
    edit_button(row(frames), tr(as_int(Text::ed_add)), may && count < kMaxFrames, [this, doc, count] { frame_window(doc, count); });
}

void Ui::frame_window(const std::shared_ptr<const edit::RdsDoc>& doc, std::size_t at) {
    const std::vector<edit::Value>& items = edit::list(doc->settings, "ps_frames");
    edit::Value start = edit::object();
    if (at < items.size()) {
        start = items[at];
    }
    auto fields = std::make_shared<std::vector<lv_obj_t*>>(3, nullptr);
    lv_obj_t* body = editor_window(tr(as_int(Text::ed_frames)), [this, doc, at, start, fields] {
        edit::Value item = start;
        const auto typed = [&fields](int i) { return std::string(lv_textarea_get_text((*fields)[static_cast<std::size_t>(i)])); };
        edit::set(item, "text", edit::text(typed(0)));
        edit::set(item, "seconds", edit::number(edit::typed_number(typed(1)).value_or(0)));
        edit::set(item, "repeats", edit::number(edit::typed_number(typed(2)).value_or(0)));
        if (item.find("enabled") == nullptr) {
            edit::set(item, "enabled", edit::boolean(true));
        }
        rds_change(doc, [at, &item](edit::Value& settings) {
            edit::Value& frames = edit::child(settings, "ps_frames", edit::Kind::Array);
            if (at < frames.items.size()) {
                frames.items[at] = item;
            } else {
                frames.items.push_back(item);
            }
        });
    });
    (*fields)[0] = editor_field(body, 0, tr(as_int(Text::ed_text)), edit::string_of(start, "text"), 64, false);
    (*fields)[1] = editor_field(body, 2, tr(as_int(Text::ed_seconds)), edit::plain(edit::num(start, "seconds", 3), 1), 5, true);
    (*fields)[2] = editor_field(body, 3, tr(as_int(Text::ed_repeats)), edit::plain(edit::num(start, "repeats", 1)), 2, true);
    lv_textarea_set_accepted_chars((*fields)[1], ".,0123456789");
}

void Ui::rds_messages(const std::shared_ptr<const edit::RdsDoc>& doc) {
    const Palette& colors = theme(model_.settings.theme);
    const bool may = may_edit(Editing::Rds);
    lv_obj_t* box = card(tr(as_int(Text::ed_tab_messages)), colors.border);
    if (doc->cannot_send("rt_messages")) {
        wrapped(box, tr(as_int(Text::ed_not_sent)), colors.warning);
    }
    rds_feature(box, doc, Text::ed_rotation, "rt_messages", true);
    rds_flag(box, doc, Text::ed_rt_clear, "rt_clear");
    const std::vector<edit::Value>& items = edit::list(doc->settings, "rt_messages");
    for (std::size_t i = 0; i < items.size(); ++i) {
        const edit::Value& item = items[i];
        const bool on = edit::flag(item, "enabled", true);
        const bool timed = edit::string_of(item, "by") != "count";
        lv_obj_t* holder = card("", on ? colors.accent : colors.border);
        data_text(wrapped(holder, edit::string_of(item, "text"), on ? colors.text : colors.muted));
        lv_obj_t* line = row(holder);
        label(line, timed ? edit::plain(edit::num(item, "seconds"), 1) + " s" : "x" + edit::plain(edit::num(item, "count")), 0,
              colors.muted);
        edit_button(line, tr(as_int(on ? Text::ed_turn_off : Text::ed_turn_on)), may, [this, doc, i, on] {
            rds_change(doc, [i, on](edit::Value& settings) {
                edit::set(edit::child(settings, "rt_messages", edit::Kind::Array).items[i], "enabled", edit::boolean(!on));
            });
        });
        edit_button(line, tr(as_int(Text::cfg_edit)), may, [this, doc, i] { message_window(doc, i); });
        if (i > 0) {
            lv_obj_t* up = edit_button(line, LV_SYMBOL_UP, may, [this, doc, i] {
                rds_change(doc, [i](edit::Value& settings) {
                    std::vector<edit::Value>& list = edit::child(settings, "rt_messages", edit::Kind::Array).items;
                    std::swap(list[i - 1], list[i]);
                });
            });
            lv_obj_set_style_text_font(lv_obj_get_child(up, 0), &lv_font_montserrat_24, 0);
        }
        edit_button(line, tr(as_int(Text::ed_delete)), may, [this, doc, i] {
            rds_change(doc, [i](edit::Value& settings) { edit::remove_item(settings, "rt_messages", i); });
        });
    }
    const std::size_t count = items.size();
    edit_button(row(content_), tr(as_int(Text::ed_add)), may && count < kMaxMessages, [this, doc, count] { message_window(doc, count); });
}

void Ui::message_window(const std::shared_ptr<const edit::RdsDoc>& doc, std::size_t at) {
    const std::vector<edit::Value>& items = edit::list(doc->settings, "rt_messages");
    edit::Value start = edit::object();
    if (at < items.size()) {
        start = items[at];
    }
    const bool counted = edit::string_of(start, "by") == "count";
    auto fields = std::make_shared<std::vector<lv_obj_t*>>(2, nullptr);
    lv_obj_t* body = editor_window(tr(as_int(Text::ed_text)), [this, doc, at, start, counted, fields] {
        edit::Value item = start;
        edit::set(item, "text", edit::text(lv_textarea_get_text((*fields)[0])));
        const double number = edit::typed_number(lv_textarea_get_text((*fields)[1])).value_or(0);
        edit::set(item, counted ? "count" : "seconds", edit::number(number));
        rds_change(doc, [at, &item](edit::Value& settings) {
            edit::Value& messages = edit::child(settings, "rt_messages", edit::Kind::Array);
            if (at < messages.items.size()) {
                messages.items[at] = item;
            } else {
                messages.items.push_back(item);  // the server fills in what a new one does not say
            }
        });
    });
    (*fields)[0] = editor_field(body, 0, tr(as_int(Text::ed_text)), edit::string_of(start, "text"), 64, false);
    lv_obj_set_width((*fields)[0], 810);
    (*fields)[1] = editor_field(body, 2, tr(as_int(counted ? Text::ed_repeats : Text::ed_seconds)),
                                edit::plain(edit::num(start, counted ? "count" : "seconds", counted ? 3 : 30), 1), 5, true);
    lv_textarea_set_accepted_chars((*fields)[1], ".,0123456789");
}

// A row of chips to choose a saved set, or the settings themselves.
void Ui::preset_chips(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, const std::string& now, bool may,
                      std::function<void(const std::string&)> choose) {
    lv_obj_t* line = row(parent);
    edit_button(line, tr(as_int(Text::ed_own)), may, [choose] { choose(std::string()); }, now.empty());
    for (const std::string& name : doc->preset_names()) {
        lv_obj_t* chip = edit_button(line, name, may, [choose, name] { choose(name); }, now == name);
        data_text(lv_obj_get_child(chip, 0));
    }
}

// The slots of a week or of dates, of RDS or of the level: on and off, change and delete each.
void Ui::slot_rows(const edit::Value& table, bool dated, bool level, bool may,
                   std::function<void(std::size_t, const edit::Slot*)> change, std::function<void(std::size_t)> open) {
    const Palette& colors = theme(model_.settings.theme);
    const std::vector<edit::Value>& items = edit::list(table, dated ? "dates" : "week");
    for (std::size_t i = 0; i < items.size(); ++i) {
        const edit::Slot slot = edit::slot_of(items[i], dated, level);
        lv_obj_t* holder = card("", slot.enabled ? colors.accent : colors.border);
        lv_obj_t* top = row(holder);
        data_text(label(top, slot.from + " - " + slot.to, 1, slot.enabled ? colors.text : colors.muted));
        data_text(label(top, level ? slot.value + " dB" : slot.value, 1, colors.ok));
        if (dated) {
            data_text(label(top, slot.date, 0, colors.muted));
        } else {
            std::string days;
            for (int d = 0; d < 7; ++d) {
                if (slot.days & (1 << d)) {
                    days += std::string(days.empty() ? "" : " ") + tr(as_int(kDayNames[d]));
                }
            }
            label(top, days, 0, colors.muted);
        }
        lv_obj_t* orders = row(holder);
        edit_button(orders, tr(as_int(slot.enabled ? Text::ed_turn_off : Text::ed_turn_on)), may, [change, i, slot] {
            edit::Slot other = slot;
            other.enabled = !slot.enabled;
            change(i, &other);
        });
        edit_button(orders, tr(as_int(Text::cfg_edit)), may, [open, i] { open(i); });
        edit_button(orders, tr(as_int(Text::ed_delete)), may, [change, i] { change(i, nullptr); });
    }
}

void Ui::slot_window(const edit::Slot& start, bool level, const std::vector<std::string>& values,
                     std::function<void(const edit::Slot&)> accept) {
    const Palette& colors = theme(model_.settings.theme);
    struct Fields {
        lv_obj_t* value = nullptr;
        lv_obj_t* from = nullptr;
        lv_obj_t* to = nullptr;
        lv_obj_t* priority = nullptr;
        lv_obj_t* date = nullptr;
        lv_obj_t* day[7] = {};
    };
    auto f = std::make_shared<Fields>();
    lv_obj_t* body = editor_window(tr(as_int(start.dated ? Text::ed_dates : Text::ed_slots)),
                                   [f, start, level, values, accept = std::move(accept)] {
        edit::Slot slot = start;
        if (level) {
            slot.value = lv_textarea_get_text(f->value);
        } else {
            const std::uint32_t chosen = lv_dropdown_get_selected(f->value);
            slot.value = chosen < values.size() ? values[chosen] : std::string();
        }
        slot.from = lv_textarea_get_text(f->from);
        slot.to = lv_textarea_get_text(f->to);
        slot.priority = static_cast<int>(edit::typed_number(lv_textarea_get_text(f->priority)).value_or(0));
        if (start.dated) {
            slot.date = lv_textarea_get_text(f->date);
        } else {
            slot.days = 0;
            for (int d = 0; d < 7; ++d) {
                if (lv_obj_has_state(f->day[d], LV_STATE_CHECKED)) {
                    slot.days |= 1 << d;
                }
            }
        }
        accept(slot);
    });
    if (level) {
        f->value = editor_field(body, 0, "dB", start.value, 6, true);
        lv_textarea_set_accepted_chars(f->value, "+-.,0123456789");
    } else {
        std::string options;
        int chosen = 0;
        for (std::size_t i = 0; i < values.size(); ++i) {
            options += (i == 0 ? "" : "\n") + values[i];
            chosen = values[i] == start.value ? static_cast<int>(i) : chosen;
        }
        f->value = editor_choice(body, 0, tr(as_int(Text::ed_presets)), options, chosen);
    }
    f->priority = editor_field(body, 1, tr(as_int(Text::ed_priority)), std::to_string(start.priority), 1, true);
    f->from = editor_field(body, 2, tr(as_int(Text::ed_from)), start.from, 5, false);
    f->to = editor_field(body, 3, tr(as_int(Text::ed_to)), start.to, 5, false);
    if (start.dated) {
        f->date = editor_field(body, 4, tr(as_int(Text::ed_date)), start.date, 10, false);
        return;
    }
    for (int d = 0; d < 7; ++d) {
        lv_obj_t* day = lv_button_create(body);
        f->day[d] = day;
        lv_obj_set_size(day, 130, 52);
        lv_obj_set_pos(day, 4 + d * 140, 2 * 56 + 8);
        lv_obj_add_flag(day, LV_OBJ_FLAG_CHECKABLE);
        lv_obj_set_style_shadow_width(day, 0, 0);
        lv_obj_set_style_bg_color(day, lv_color_hex(colors.border), 0);
        lv_obj_set_style_bg_color(day, lv_color_hex(colors.accent), static_cast<lv_style_selector_t>(LV_STATE_CHECKED));
        if (start.days & (1 << d)) {
            lv_obj_add_state(day, LV_STATE_CHECKED);
        }
        lv_obj_center(label(day, tr(as_int(kDayNames[d])), 0, 0xFFFFFF));
    }
}

void Ui::rds_schedule(const std::shared_ptr<const edit::RdsDoc>& doc) {
    const Palette& colors = theme(model_.settings.theme);
    const bool may = may_edit(Editing::Rds);
    const edit::Value empty = edit::object();
    const edit::Value* found = doc->settings.find("timetable");
    const edit::Value table = found != nullptr ? *found : empty;
    const std::vector<std::string> presets = doc->preset_names();
    const auto in_table = [this, doc](const std::function<void(edit::Value&)>& alter) {
        rds_change(doc, [&alter](edit::Value& settings) { alter(edit::child(settings, "timetable", edit::Kind::Object)); });
    };

    lv_obj_t* box = card(tr(as_int(Text::ed_tab_schedule)), colors.border);
    rds_feature(box, doc, Text::ed_timetable_on, "timetable", false);
    rds_feature(box, doc, Text::ed_schedule_on, "schedule", false);
    if (presets.empty()) {
        wrapped(box, tr(as_int(Text::ed_no_presets)), colors.warning);
        return;
    }
    label(box, tr(as_int(Text::ed_default)), 0, colors.muted);
    preset_chips(box, doc, edit::string_of(table, "default_preset"), may, [in_table](const std::string& name) {
        in_table([&name](edit::Value& t) { edit::set(t, "default_preset", edit::text(name)); });
    });

    const std::string forced = edit::string_of(table, "override_preset");
    const std::string until = edit::string_of(table, "override_until");
    label(box, tr(as_int(Text::ed_override)), 0, colors.muted);
    preset_chips(box, doc, forced, may, [this, doc, in_table, until](const std::string& name) {
        if (name.empty()) {
            in_table([](edit::Value& t) {
                edit::set(t, "override_preset", edit::text(""));
                edit::set(t, "override_until", edit::text(""));
            });
            return;
        }
        // until when: asked with today, from the clock of the server, already written
        const std::string start = !until.empty() ? until : (model_.level && !model_.level->local_now.empty() ? model_.level->local_now : "");
        value_window(tr(as_int(Text::ed_until)), start, 16, false, [in_table, name](const std::string& typed) {
            in_table([&name, &typed](edit::Value& t) {
                edit::set(t, "override_preset", edit::text(name));
                edit::set(t, "override_until", edit::text(typed));
            });
        });
    });
    if (!forced.empty() && !until.empty()) {
        edit_row(box, tr(as_int(Text::ed_until)), until, true);
    }

    for (const bool dated : {false, true}) {
        label(content_, tr(as_int(dated ? Text::ed_dates : Text::ed_slots)), 1, colors.text);
        const std::size_t count = edit::list(table, dated ? "dates" : "week").size();
        const auto open = [this, doc, table, dated, presets, in_table](std::size_t at) {
            const std::vector<edit::Value>& items = edit::list(table, dated ? "dates" : "week");
            edit::Slot start;
            start.value = presets.front();
            if (at < items.size()) {
                start = edit::slot_of(items[at], dated, false);
            } else if (dated && model_.level && model_.level->local_now.size() >= 10) {
                start.date = model_.level->local_now.substr(0, 10);
            }
            start.dated = dated;
            slot_window(start, false, presets, [in_table, at](const edit::Slot& slot) {
                in_table([&slot, at](edit::Value& t) { edit::put_slot(t, slot, at, false); });
            });
        };
        slot_rows(table, dated, false, may, [in_table, dated](std::size_t at, const edit::Slot* slot) {
            in_table([at, slot, dated](edit::Value& t) {
                if (slot != nullptr) {
                    edit::put_slot(t, *slot, at, false);
                } else {
                    edit::remove_item(t, dated ? "dates" : "week", at);
                }
            });
        }, open);
        edit_button(row(content_), tr(as_int(Text::ed_add)), may && count < kMaxSlots, [open, count] { open(count); });
    }
}

void Ui::rds_sources(const std::shared_ptr<const edit::RdsDoc>& doc) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* box = card(tr(as_int(Text::ed_tab_sources)), colors.border);
    rds_feature(box, doc, Text::ed_sources_on, "sources", false);
    wrapped(box, tr(as_int(Text::ed_sources_studio)), colors.muted);
    if (!model_.sources || !model_.sources->loaded) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    const std::shared_ptr<const edit::SourcesDoc> sources = model_.sources;
    if (sources->rows.empty()) {
        note(tr(as_int(Text::ed_no_sources)), colors.muted);
        return;
    }
    const bool may = may_edit(Editing::Rds) && edit::sources_writable(*sources);
    for (std::size_t i = 0; i < sources->rows.size(); ++i) {
        const edit::SourceRow& source = sources->rows[i];
        lv_obj_t* holder = card("", source.error.empty() ? (source.enabled ? colors.accent : colors.border) : colors.warning);
        lv_obj_t* top = row(holder);
        data_text(label(top, source.name.empty() ? source.id : source.name, 1, colors.text));
        data_text(label(top, source.type, 0, colors.muted));
        data_text(label(top, source.status + (source.error.empty() ? "" : "  " + source.error), 0,
                        source.error.empty() ? colors.muted : colors.warning));
        if (!source.ps.empty() || !source.radiotext.empty()) {
            data_text(wrapped(holder, source.ps + "  " + source.radiotext, colors.muted));
        }
        lv_obj_t* orders = row(holder);
        const bool on = source.enabled;
        edit_button(orders, tr(as_int(on ? Text::ed_turn_off : Text::ed_turn_on)), may, [this, sources, i, on] {
            edit::Value list = sources->sources;
            edit::set(list.items[i], "enabled", edit::boolean(!on));
            send_change(edit::Target::Sources, sources->revision, list);
        });
    }
    if (!edit::sources_writable(*sources)) {
        wrapped(content_, tr(as_int(Text::ed_source_studio)), colors.warning);
    }
}

// ---- output level ----

void Ui::level_change(const std::shared_ptr<const edit::LevelDoc>& doc, const std::function<void(edit::Value&)>& alter) {
    edit::Value table = doc->timetable;
    alter(table);
    send_change(edit::Target::Level, doc->revision, table);
}

void Ui::build_level() {
    const Palette& colors = theme(model_.settings.theme);
    edit_button(row(content_), std::string("<  ") + tr(as_int(Text::nav_pa)), true, [this] { show(Page::Power); });
    lv_obj_set_style_text_font(lv_obj_get_child(lv_obj_get_child(lv_obj_get_child(content_, -1), 0), 0),
                               lv_obj_get_style_text_font(state_label_, LV_PART_MAIN), 0);
    if (!server_page()) {
        return;
    }
    if (!model_.level || !model_.level->loaded) {
        note(tr(as_int(Text::list_unavailable)), colors.warning);
        return;
    }
    const std::shared_ptr<const edit::LevelDoc> doc = model_.level;
    edit_note();
    edit_reason(Editing::Timetable);
    const auto db = [](const std::optional<double>& value) { return value ? edit::plain(*value, 1) + " dB" : std::string(); };

    lv_obj_t* head = card(tr(as_int(Text::pw_title)), colors.accent);
    edit_row(head, tr(as_int(Text::pw_level)), db(doc->level), true);
    edit_row(head, tr(as_int(Text::pw_configured)), db(doc->configured), true);
    if (doc->limit) {
        edit_row(head, tr(as_int(Text::pw_ceiling)), db(doc->limit), true);
        wrapped(head, tr(as_int(Text::ed_limit_note)), colors.muted);
    }

    // by hand: the level setting of the channel, which the server takes only with the RF off
    lv_obj_t* manual = card(tr(as_int(Text::ed_manual)), colors.border);
    const SettingsView& equipment = model_.detail.equipment;
    if (model_.write != WritePhase::Idle) {
        const bool refused = model_.write == WritePhase::Refused;
        std::string said = tr(as_int(model_.write == WritePhase::Sending ? Text::cfg_sending
                                     : model_.write == WritePhase::Done  ? Text::cfg_applied
                                                                         : Text::cfg_refused));
        if (refused) {
            said += ": " + write_words(doc->limit);
        }
        wrapped(manual, said, refused ? colors.danger : (model_.write == WritePhase::Done ? colors.ok : colors.text));
    }
    const bool rf_off = equipment.valid && equipment.rf_off;
    lv_obj_t* line = edit_row(manual, tr(as_int(Text::pw_configured)), db(doc->configured), true);
    const std::string now = doc->configured ? edit::plain(*doc->configured, 1) : std::string();
    edit_button(line, tr(as_int(Text::ed_set_level)), may_edit(Editing::Level) && rf_off && model_.write != WritePhase::Sending, [this, now] {
        value_window(tr(as_int(Text::ed_manual)), now, 6, true, [this](const std::string& typed) {
            const auto number = edit::typed_number(typed);
            pending_key_ = "fm.1.level_db";
            pending_literal_ = number ? edit::plain(*number, 1) : json::quote(typed);
            pending_apply_ = Apply::RfOff;
            close_dialog();
            protect(Question::Write);
        });
    });
    if (!editing(model_.settings, Editing::Level)) {
        wrapped(manual, tr(as_int(Text::ed_off_here)), colors.warning);
    } else if (equipment.valid && !equipment.rf_off) {
        wrapped(manual, tr(as_int(Text::cfg_rf_off_only)), colors.warning);
    }

    const edit::Value& table = doc->timetable;
    const bool may = may_edit(Editing::Timetable);
    const auto level_of = [&table](const char* key) {
        const edit::Value* v = table.find(key);
        return v != nullptr && v->kind == edit::Kind::Number ? edit::plain(v->number, 1) : std::string();
    };

    // for a while: the override, until a time of the station
    lv_obj_t* temporary = card(tr(as_int(Text::ed_level_override)), colors.border);
    const std::string forced = level_of("override_level_db");
    const std::string until = edit::string_of(table, "override_until");
    lv_obj_t* held = edit_row(temporary, tr(as_int(Text::ed_until)), forced.empty() ? std::string() : forced + " dB  " + until, true);
    edit_button(held, tr(as_int(Text::cfg_edit)), may, [this, doc, forced, until] {
        auto fields = std::make_shared<std::vector<lv_obj_t*>>(2, nullptr);
        lv_obj_t* body = editor_window(tr(as_int(Text::ed_level_override)), [this, doc, fields] {
            const std::string level = lv_textarea_get_text((*fields)[0]);
            const std::string when = lv_textarea_get_text((*fields)[1]);
            level_change(doc, [&level, &when](edit::Value& t) {
                const auto number = edit::typed_number(level);
                edit::set(t, "override_level_db", number ? edit::number(*number) : edit::text(level));
                edit::set(t, "override_until", edit::text(when));
            });
        });
        (*fields)[0] = editor_field(body, 0, "dB", forced, 6, true);
        lv_textarea_set_accepted_chars((*fields)[0], "+-.,0123456789");
        (*fields)[1] = editor_field(body, 1, tr(as_int(Text::ed_until)), until.empty() ? doc->local_now : until, 16, false);
    });
    edit_button(held, tr(as_int(Text::ed_cancel_override)), may && !forced.empty(), [this, doc] {
        level_change(doc, [](edit::Value& t) {
            edit::set(t, "override_level_db", edit::none());
            edit::set(t, "override_until", edit::text(""));
        });
    });

    lv_obj_t* plan = card(tr(as_int(Text::pw_timetable)), colors.border);
    switch_row(plan, tr(as_int(Text::ed_timetable_on)), edit::flag(table, "enabled"), may, [this, doc](bool on) {
        level_change(doc, [on](edit::Value& t) { edit::set(t, "enabled", edit::boolean(on)); });
    });
    const std::string rest = level_of("default_level_db");
    lv_obj_t* other = edit_row(plan, tr(as_int(Text::ed_default)), rest.empty() ? tr(as_int(Text::pw_configured)) : rest + " dB");
    edit_button(other, tr(as_int(Text::cfg_edit)), may, [this, doc, rest] {
        value_window(tr(as_int(Text::ed_default)), rest, 6, true, [this, doc](const std::string& typed) {
            level_change(doc, [&typed](edit::Value& t) {
                const auto number = edit::typed_number(typed);
                edit::set(t, "default_level_db", typed.empty() ? edit::none() : (number ? edit::number(*number) : edit::text(typed)));
            });
        });
    });
    const std::string ramp = edit::plain(edit::num(table, "ramp_seconds"));
    lv_obj_t* slope = edit_row(plan, tr(as_int(Text::ed_ramp)), ramp + " s", true);
    edit_button(slope, tr(as_int(Text::cfg_edit)), may, [this, doc, ramp] {
        value_window(tr(as_int(Text::ed_ramp)), ramp, 3, true, [this, doc](const std::string& typed) {
            level_change(doc, [&typed](edit::Value& t) {
                edit::set(t, "ramp_seconds", edit::number(edit::typed_number(typed).value_or(-1)));
            });
        });
    });

    for (const bool dated : {false, true}) {
        label(content_, tr(as_int(dated ? Text::ed_dates : Text::ed_slots)), 1, colors.text);
        const std::size_t count = edit::list(table, dated ? "dates" : "week").size();
        const auto open = [this, doc, dated](std::size_t at) {
            const std::vector<edit::Value>& items = edit::list(doc->timetable, dated ? "dates" : "week");
            edit::Slot start;
            start.value = "-6";
            if (at < items.size()) {
                start = edit::slot_of(items[at], dated, true);
            } else if (dated && doc->local_now.size() >= 10) {
                start.date = doc->local_now.substr(0, 10);
            }
            start.dated = dated;
            slot_window(start, true, {}, [this, doc, at](const edit::Slot& slot) {
                level_change(doc, [&slot, at](edit::Value& t) { edit::put_slot(t, slot, at, true); });
            });
        };
        slot_rows(table, dated, true, may, [this, doc, dated](std::size_t at, const edit::Slot* slot) {
            level_change(doc, [at, slot, dated](edit::Value& t) {
                if (slot != nullptr) {
                    edit::put_slot(t, *slot, at, true);
                } else {
                    edit::remove_item(t, dated ? "dates" : "week", at);
                }
            });
        }, open);
        edit_button(row(content_), tr(as_int(Text::ed_add)), may && count < kMaxSlots, [open, count] { open(count); });
    }
}

// Why the server refused a change of a setting of the equipment, in words where the screen has them.
std::string Ui::write_words(const std::optional<double>& limit) const {
    if (model_.write_why.empty()) {
        return tr(as_int(Text::no_answer));
    }
    if (model_.write_why.find("above_licensed_limit") != std::string::npos) {
        std::string said = tr(as_int(Text::ed_r_limit));
        if (limit) {
            said += " (" + edit::plain(*limit, 1) + " dB)";
        }
        return said;
    }
    return model_.write_why;
}

// ---- what may be changed from this screen ----

void Ui::build_editing_switches() {
    const Palette& colors = theme(model_.settings.theme);
    static constexpr Text kNames[kEditings] = {Text::set_ed_equipment, Text::nav_rds, Text::pw_title, Text::pw_timetable,
                                               Text::set_ed_multiplex, Text::set_ed_network,
                                               Text::set_ed_analyzer};
    label(content_, tr(as_int(Text::set_editing)), 1, colors.text);
    lv_obj_t* box = card("", colors.border);
    for (int i = 0; i < kEditings; ++i) {
        const bool on = editing(model_.settings, static_cast<Editing>(i));
        switch_row(box, tr(as_int(kNames[i])), on, true, [this, i](bool wanted) {
            // taking away is free; giving back asks for the technician code where one is set
            if (wanted && model_.code_set) {
                pending_editing_ = i;
                ask_code(Question::EnableEdit);
            } else if (actions_.set_editing) {
                actions_.set_editing(i, wanted);
            }
        });
    }
}

void Ui::show_rds(std::size_t tab) {
    rds_tab_ = tab < sizeof kRdsTabs / sizeof kRdsTabs[0] ? tab : 0;
    show(Page::Rds);
}

}  // namespace synwave::hmi
