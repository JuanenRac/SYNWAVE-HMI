// =============================================================================
// SYNWAVE - main/net.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The server over the network: a task of its own reads it every second and sends the request to mute at once.
// It runs while a server is set up and the settings allow it (core/settings.hpp), for the pages of the screen; its
// state and its mute are used only while the data source is the network.
#pragma once

#include <cstdint>
#include <string>

#include "config_form.hpp"
#include "detail.hpp"
#include "led_effects.hpp"
#include "lists.hpp"
#include "server_client.hpp"
#include "settings.hpp"

namespace synwave::hmi::net {

struct Snapshot {
    bool linked = false;
    EquipmentState state = EquipmentState::Unknown;
    NetMute mute = NetMute::None;
    bool may_mute = false;
    bool audit_only = false;  // the token reads the audit and nothing else
    bool may_configure = false;
    bool may_programme = false;
    bool may_arm = false;
    RenewNote renew_note = RenewNote::None;  // of the last renewal of the time without a reference
    int write = 0;  // of the last change of settings: 0 none, 1 being sent, 2 applied, 3 refused
    std::string write_why;
    Details detail;  // not valid without an answer of the last 3 s
    std::string user;  // signed in with a PIN; may_configure and may_programme are then those of that person
    AccountNote account = AccountNote::None;
    ListState list_state = ListState::Idle;
    ListPage list;
};

void start(const Settings& settings);
void configure(const Settings& settings);
void mute();
// Asks the server to stop and disarm. There is no order to arm or to activate.
void stop();
// Renews the time without a reference, FM only; called only once a person confirmed it.
void renew_holdover();
// What the open page needs read besides the usual: 0 nothing, 1 the FM snapshots, 2 the DAB ones, 3 the settings.
void watch(int what);
// Writes one setting (`literal` is its value as JSON writes it) or, with an empty key, goes back to the values before the
// last change. The server checks and audits it.
void write(const std::string& key, const std::string& literal, long long generation, bool confirm);
// The list the open page shows, from which row; ListKind::None closes it.
void open_list(ListKind kind, std::size_t offset);
// Which source feeds a station; called only once a person confirmed it. The server checks who asks.
void select_source(const std::string& program, const std::string& source);
// Signing in with a PIN and out, and setting one's own PIN with the password. HTTPS only. The server decides.
void sign_in(const std::string& user, const std::string& pin);
void sign_out();
void set_pin(const std::string& user, const std::string& password, const std::string& pin);
// Pairing: the SHA-256 fingerprint of the certificate the server at this HTTPS address presents, empty when there is
// none to read. No token is sent. It blocks, and nothing is trusted until a person confirms it.
std::string read_fingerprint(const std::string& server_url);
Snapshot snapshot(std::uint64_t now_ms);

}  // namespace synwave::hmi::net
