// =============================================================================
// SYNWAVE - main/ui_dab_network.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The network settings of a DAB multiplex on the screen: ZeroMQ encoder inputs, live changes and EDI destinations, of
// the multiplex of the streaming stations and of the DAB chain (the outputs of the DAB page). A draft is changed in
// windows, sent whole only once confirmed, and the server decides. With screen PINs on the server refuses it, and the
// screen says so. Software only: no radio output.
#include <cstdlib>
#include <string>

#include "themes.hpp"
#include "ui.hpp"

LV_FONT_DECLARE(synwave_font_latin_s);
LV_FONT_DECLARE(synwave_font_latin_m);

namespace synwave::hmi {

namespace {

int as_int(Text id) { return static_cast<int>(id); }

// Addresses and ports are Latin text in every language of the screen.
void as_data(lv_obj_t* object) { lv_obj_set_style_text_font(object, &synwave_font_latin_s, 0); }

void as_column(lv_obj_t* body) {
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 8, 0);
    lv_obj_set_style_pad_all(body, 4, 0);
}

}  // namespace

// What is in use, as a few lines: the two switches and one line for each destination and input.
void Ui::network_summary(lv_obj_t* parent, const NetSettings& net) {
    const Palette& colors = theme(model_.settings.theme);
    lv_obj_t* states = row(parent);
    for (const auto& [name, on] : {std::pair<Text, bool>{Text::dn_zmq, net.zmq_enabled}, {Text::dn_watch, net.watch_multiplex}}) {
        label(states, std::string(tr(as_int(name))) + ": " + tr(as_int(on ? Text::ed_on : Text::ed_off)), 0, on ? colors.ok : colors.muted);
    }
    for (const NetInput& input : net.inputs) {
        lv_obj_t* line = row(parent);
        label(line, std::string(tr(as_int(Text::dn_subch))) + " " + std::to_string(input.subchannel), 0, colors.muted);
        as_data(label(line, "ZeroMQ " + input.address + ":" + std::to_string(input.port), 0, colors.text));
    }
    for (const NetDestination& item : net.destinations) {
        lv_obj_t* line = row(parent);
        label(line, tr(as_int(Text::dn_dests)), 0, colors.muted);
        as_data(label(line, net_destination_line(item), 0, item.enabled ? colors.text : colors.muted));
        label(line, tr(as_int(item.enabled ? Text::ed_on : Text::ed_off)), 0, item.enabled ? colors.ok : colors.muted);
    }
}

// The card under the outputs of the DAB page.
void Ui::build_chain_network() {
    const Palette& colors = theme(model_.settings.theme);
    const ChainNetworkView& chain = model_.chain_network;
    lv_obj_t* box = card(tr(as_int(Text::dn_chain)), colors.border);
    const auto say = [this, box](Text words, std::uint32_t color) { wrapped(box, tr(as_int(words)), color); };
    if (!chain.loaded) {
        say(Text::list_unavailable, colors.warning);
        return;
    }
    if (chain.in_use) {
        network_summary(box, *chain.in_use);
    } else {
        say(Text::dn_not_reported, colors.muted);
    }
    const Text became = chain_order_text(chain.state);
    if (became != Text::count) {
        const bool bad = chain.state == "rejected" || chain.state == "rolled_back" || chain.state == "no_answer";
        lv_obj_t* line = row(box);
        label(line, tr(as_int(became)), 0, bad ? colors.danger : (chain.state == "applied" ? colors.ok : colors.warning));
        if (!chain.detail.empty()) {
            as_data(label(line, chain.detail, 0, colors.muted));
        }
    }
    if (model_.chain_write == WritePhase::Refused) {
        const edit::Answer& answer = model_.chain_answer;
        wrapped(box, std::string(tr(as_int(Text::mx_refused))) + (answer.detail.empty() ? "" : ": " + answer.detail), colors.danger);
    }
    if (model_.pin_mode) {
        say(Text::dn_pin, colors.warning);
    } else if (!editing(model_.settings, Editing::ChainNetwork)) {
        say(Text::ed_off_here, colors.warning);
    } else if (!model_.may_change) {
        say(Text::mx_no_right, colors.warning);
    } else if (!chain.enabled) {
        say(Text::dn_not_set, colors.muted);
    } else if (!chain.takes_network) {
        say(Text::dn_not_taken, colors.muted);
    } else if (!chain.can_apply) {
        say(Text::dn_not_ready, colors.warning);
    } else {
        edit_button(row(box), tr(as_int(Text::mx_edit)), true, [this] { network_open(true); }, true);
    }
}

void Ui::network_open(bool chain) {
    net_chain_ = chain;
    const std::optional<NetSettings>& in_use = chain ? model_.chain_network.in_use : model_.streams.network;
    net_draft_ = in_use ? *in_use : NetSettings();
    network_window();
}

// Sends the draft once confirmed (and, without anybody signed in, after the technician code).
void Ui::network_save() {
    if (net_problem(net_draft_) != Text::count) {
        return;
    }
    if (net_chain_) {
        close_dialog();
        protect(Question::ChainNetwork);
    } else {
        stations_order("/api/stations/network", net_literal(net_draft_, false), Text::mx_q_apply);
    }
}

void Ui::network_window() {
    const Palette& colors = theme(model_.settings.theme);
    const Text problem = net_problem(net_draft_);
    // with the function switched off on the server only switching off and taking away is taken
    const bool off = !net_chain_ && !model_.streams.switches.network && !net_turns_off(net_draft_);
    lv_obj_t* body = editor_window(tr(as_int(net_chain_ ? Text::dn_chain : Text::dn_title)),
                                   problem == Text::count && !off ? std::function<void()>([this] { network_save(); }) : std::function<void()>());
    as_column(body);
    wrapped(body, tr(as_int(Text::dn_note)), colors.muted);
    if (problem != Text::count) {
        wrapped(body, tr(as_int(problem)), colors.danger);
    }
    if (off) {
        wrapped(body, tr(as_int(Text::mx_e_off)), colors.warning);
    }
    switch_row(body, tr(as_int(Text::dn_zmq)), net_draft_.zmq_enabled, true, [this](bool on) {
        net_draft_.zmq_enabled = on;
        network_window();
    });
    switch_row(body, tr(as_int(Text::dn_watch)), net_draft_.watch_multiplex, true, [this](bool on) {
        net_draft_.watch_multiplex = on;
        network_window();
    });
    const auto heading = [this, body, &colors](Text name, bool none) {
        label(body, tr(as_int(name)), 1, colors.text);
        if (none) {
            label(body, tr(as_int(Text::dn_none)), 0, colors.muted);
        }
    };
    if (net_chain_) {
        heading(Text::dn_inputs, net_draft_.inputs.empty());
        for (std::size_t i = 0; i < net_draft_.inputs.size(); ++i) {
            const NetInput& input = net_draft_.inputs[i];
            lv_obj_t* line = row(body);
            label(line, std::string(tr(as_int(Text::dn_subch))) + " " + std::to_string(input.subchannel), 0, colors.muted);
            lv_obj_t* said = label(line, input.address + ":" + std::to_string(input.port), 0, colors.text);
            lv_obj_set_style_text_font(said, &synwave_font_latin_m, 0);
            edit_button(line, tr(as_int(Text::mx_edit)), true, [this, i] { input_window(i); });
            edit_button(line, tr(as_int(Text::mx_remove)), true, [this, i] {
                net_draft_.inputs.erase(net_draft_.inputs.begin() + static_cast<std::ptrdiff_t>(i));
                network_window();
            });
        }
        edit_button(row(body), tr(as_int(Text::dn_add_input)), net_draft_.inputs.size() < kMaxZmqInputs,
                    [this] { input_window(net_draft_.inputs.size()); });
    }
    heading(Text::dn_dests, net_draft_.destinations.empty());
    for (std::size_t i = 0; i < net_draft_.destinations.size(); ++i) {
        const NetDestination& item = net_draft_.destinations[i];
        lv_obj_t* line = row(body);
        lv_obj_t* said = label(line, std::to_string(item.id) + "   " + net_destination_line(item), 0, colors.text);
        lv_obj_set_style_text_font(said, &synwave_font_latin_m, 0);
        label(line, tr(as_int(item.enabled ? Text::ed_on : Text::ed_off)), 0, item.enabled ? colors.ok : colors.muted);
        edit_button(line, tr(as_int(Text::mx_edit)), true, [this, i] { destination_window(i); });
        edit_button(line, tr(as_int(Text::mx_remove)), true, [this, i] {
            net_draft_.destinations.erase(net_draft_.destinations.begin() + static_cast<std::ptrdiff_t>(i));
            network_window();
        });
    }
    edit_button(row(body), tr(as_int(Text::dn_add_dest)), free_destination(net_draft_) != 0,
                [this] { destination_window(net_draft_.destinations.size()); });
}

void Ui::destination_window(std::size_t at) {
    NetDestination start;
    if (at < net_draft_.destinations.size()) {
        start = net_draft_.destinations[at];
    } else {
        start.id = free_destination(net_draft_);
        start.port = 12000 + start.id;
    }
    lv_obj_t* body = editor_window(std::string(tr(as_int(Text::dn_dests))) + " " + std::to_string(start.id), [this, at, start] {
        NetDestination out = start;
        out.tcp = lv_dropdown_get_selected(station_choices_[0]) == 1;
        out.address = lv_textarea_get_text(station_fields_[0]);
        out.port = std::atoi(lv_textarea_get_text(station_fields_[1]));
        out.pft = !out.tcp && lv_dropdown_get_selected(station_choices_[1]) == 1;
        out.fec = out.pft ? static_cast<int>(lv_dropdown_get_selected(station_choices_[2])) - 1 : -1;
        out.enabled = lv_dropdown_get_selected(station_choices_[3]) == 1;
        if (at < net_draft_.destinations.size()) {
            net_draft_.destinations[at] = out;
        } else {
            net_draft_.destinations.push_back(out);
        }
        network_window();
    });
    const auto words = [this](Text text) { return std::string(tr(as_int(text))); };
    const std::string off_on = words(Text::ed_off) + "\n" + words(Text::ed_on);
    std::string losses = words(Text::dn_none);
    for (int i = 0; i <= kMaxFec; ++i) {
        losses += "\n" + std::to_string(i);
    }
    station_choices_[0] = editor_choice(body, 0, words(Text::dn_kind), "UDP\nTCP", start.tcp ? 1 : 0);
    station_choices_[3] = editor_choice(body, 1, words(Text::dn_enabled), off_on, start.enabled ? 1 : 0);
    station_fields_[0] = editor_field(body, 2, words(Text::dn_address), start.address, 15, false);
    station_fields_[1] = editor_field(body, 3, words(Text::dn_port), std::to_string(start.port), 5, true);
    station_choices_[1] = editor_choice(body, 4, words(Text::dn_pft), off_on, start.pft ? 1 : 0);
    station_choices_[2] = editor_choice(body, 5, words(Text::dn_fec), losses, start.fec + 1);
}

void Ui::input_window(std::size_t at) {
    NetInput start;
    if (at < net_draft_.inputs.size()) {
        start = net_draft_.inputs[at];
    } else {
        start.subchannel = static_cast<int>(at) + 1;
        start.port = 9200 + start.subchannel;
    }
    lv_obj_t* body = editor_window(tr(as_int(Text::dn_inputs)), [this, at] {
        NetInput out;
        out.subchannel = std::atoi(lv_textarea_get_text(station_fields_[0]));
        out.address = lv_textarea_get_text(station_fields_[1]);
        out.port = std::atoi(lv_textarea_get_text(station_fields_[2]));
        if (at < net_draft_.inputs.size()) {
            net_draft_.inputs[at] = out;
        } else {
            net_draft_.inputs.push_back(out);
        }
        network_window();
    });
    station_fields_[0] = editor_field(body, 0, tr(as_int(Text::dn_subch)), std::to_string(start.subchannel), 2, true);
    station_fields_[1] = editor_field(body, 2, tr(as_int(Text::dn_address)), start.address, 15, false);
    station_fields_[2] = editor_field(body, 3, tr(as_int(Text::dn_port)), std::to_string(start.port), 5, true);
}

}  // namespace synwave::hmi
