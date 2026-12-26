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
#include <memory>
#include <optional>
#include <string>

#include "clock_view.hpp"
#include "config_form.hpp"
#include "detail.hpp"
#include "editing.hpp"
#include "ews.hpp"
#include "extras.hpp"
#include "preflight.hpp"
#include "audio_view.hpp"
#include "processor_view.hpp"
#include "led_effects.hpp"
#include "link_reason.hpp"
#include "lists.hpp"
#include "live_levels.hpp"
#include "monitor.hpp"
#include "server_client.hpp"
#include "settings.hpp"
#include "dab_network.hpp"
#include "streams.hpp"
#include "usb_api.hpp"

namespace synwave::hmi::net {

struct Snapshot {
    bool linked = false;
    LinkWhy why = LinkWhy::None;  // why there is no data of the server, when a server is meant
    std::string why_detail;
    EquipmentState state = EquipmentState::Unknown;
    NetMute mute = NetMute::None;
    bool may_mute = false;
    bool audit_only = false;  // the token reads the audit and nothing else
    bool may_configure = false;
    bool may_change = false;  // the permission to configure itself (RDS, timetables, multiplex, tuner)
    bool may_programme = false;
    bool may_arm = false;       // to renew the time without a reference
    bool may_air = false;       // the person signed in may arm and transmit
    bool may_ack = false;       // of the person signed in
    bool may_clear = false;
    bool pin_mode = false;      // the server asks for a person signed in to change anything
    bool air_on = false;        // the server lets a person signed in arm from the screen
    std::uint32_t idle_s = kIdleSeconds;  // without anybody at the screen ends a session
    int commissioned = -1;      // -1 not said, 0 never set up, 1 set up
    int modes = -1;             // what is switched on (core/menu.hpp), -1 not said
    std::shared_ptr<const FactoryProfile> equipment;  // of the factory; null: everything
    int order = 0;              // of the last order of a person: 0 none, 1 being sent, 2 accepted, 3 refused
    std::string order_why;
    HistoryView history;    // of the chart asked for
    AnalyzerView analyzer;  // while its tab is open
    Notices notices;        // while the alarms page is open
    PowerView power;        // while the amplifier page is open
    std::shared_ptr<const edit::RdsDoc> rds;          // while the RDS page is open
    std::shared_ptr<const edit::SourcesDoc> sources;  // with it
    std::shared_ptr<const edit::LevelDoc> level;      // while the RDS or the level page is open
    int edit_write = 0;  // of the last change of RDS or of the level timetable: as write
    edit::Answer edit_answer;
    int rds_profile = 3;          // how much of the RDS editor is shown (kRdsProfiles)
    ReceptionView reception;      // while the outputs of the DAB page are open
    CalibrationView calibration;  // while the analyzer tab is open
    EwsView ews;                  // while the alarms page is open and EWS from the screen is on
    int ews_write = 0;            // as WritePhase
    std::string ews_why;
    PreflightView preflight;      // while the transmitter page is open
    ClockView clock;              // of the computer
    std::shared_ptr<const std::vector<std::string>> zones;  // the time zones that can be chosen
    int clock_write = 0;          // as WritePhase
    ProcessorView processor;      // while the audio processor page is open
    int processor_write = 0;      // of the last change of it
    std::string processor_code;
    AudioView audio;              // while the listen and meters page is open
    bool audio_offered = false;   // the computer on the cable passes sound
    ProgramsView programs;        // while the system page is open
    StreamsView streams;    // while the streaming tab or the alarms page is open
    int streams_write = 0;  // of the last order that changes the multiplex: as write
    std::string streams_code, streams_field;
    ChainNetworkView chain_network;  // while the outputs of the DAB page are open
    int chain_write = 0;             // of the last network order of the DAB chain: as write
    edit::Answer chain_answer;
    int tune_write = 0;  // of the last order to the analyzer (tuning, limits or parts): as write
    RenewNote renew_note = RenewNote::None;  // of the last renewal of the time without a reference
    int write = 0;  // of the last change of settings: 0 none, 1 being sent, 2 applied, 3 refused
    std::string write_why;
    Details detail;  // not valid without an answer of the last 3 s
    std::string user;  // signed in with a PIN; may_configure and may_programme are then those of that person
    AccountNote account = AccountNote::None;
    ListState list_state = ListState::Idle;
    ListPage list;
};

// The pages over the USB link: the port task feeds this channel. It is the data source while Source::Usb is set, and
// then no address and no token of the screen are used.
usb::Channel& usb_channel();
// Whether the pages can be read and written with these settings, over whichever way is the data source.
bool usable(const Settings& settings);
void start(const Settings& settings);
void configure(const Settings& settings);
void mute();
// Asks the server to stop and disarm.
void stop();
// Sends an order of the person signed in: arm, confirm an arming, acknowledge or clear an alarm. Without a session
// nothing is sent. The server checks who asks and audits it.
void order(const Order& order);
// Somebody is at the screen: the session of the person signed in is kept open.
void touch();
// Renews the time without a reference, FM only; called only once a person confirmed it.
void renew_holdover();
// What the open page needs read besides the usual: 0 nothing, 1 the FM snapshots, 2 the DAB ones, 3 the settings,
// 4 the history, 5 the analyzer (FM), 6 the analyzer (DAB), 7 programme and RDS, 8 the streaming stations, 9 the output
// level, 10 the RDS to change, 11 the level timetable to change (with the settings), 12 the outputs of the DAB page,
// 13 every output, 14 the system page.
void watch(int what);
// Which chart the history page shows.
void history(const HistoryAsk& ask);
// Writes one setting (`literal` is its value as JSON writes it) or, with an empty key, goes back to the values before the
// last change. The server checks and audits it.
void write(const std::string& key, const std::string& literal, long long generation, bool confirm);
// Changes the multiplex of streaming stations; called only once a person confirmed it. The server checks who asks.
void stations(const std::string& path, const std::string& body);
// Hands network settings to the DAB chain; called only once a person confirmed it. The server checks who asks.
void chain_network(const NetSettings& wanted);
// Changes RDS or the level timetable; called only once a person confirmed it. The server checks who asks.
void change(const edit::Change& change);
// Where the receiver of the analyzer listens; called only once a person confirmed it.
void tune(const std::string& body);
// Changes the limits or the parts of the report of the analyzer (rf::kAlarmsPath or rf::kOptionsPath), its calibration
// (kCalibrationPath) or a switch of the EDI reception (kReceptionSwitchPath); called only once a person confirmed it. The server checks who asks.
void analyzer(const std::string& path, const std::string& body);
// The unit of the audio processor whose meters are read, and one change of the processor (its routes only).
void processor_unit(const std::string& unit);
void processor(const std::string& path, const std::string& body);
// A change of the clock of the computer: the JSON of what changes.
void clock(const std::string& parameters);
// The source of the audio path whose levels are read.
void audio_source(const std::string& source);
// The authorization of the person signed in, or empty.
std::string bearer();
// The list the open page shows, from which row; ListKind::None closes it.
void open_list(ListKind kind, std::size_t offset);
// Which source feeds a station; called only once a person confirmed it. The server checks who asks.
void select_source(const std::string& program, const std::string& source);
// Signing in with a PIN and out, and setting one's own PIN with the password. HTTPS only. The server decides.
void sign_in(const std::string& user, const std::string& pin);
void sign_out();
void set_pin(const std::string& user, const std::string& password, const std::string& pin, const std::string& code);
// Pairing: the SHA-256 fingerprint of the certificate the server at this HTTPS address presents, empty when there is
// none to read. No token is sent. It blocks, and nothing is trusted until a person confirms it.
std::string read_fingerprint(const std::string& server_url);
// How much of the RDS editor to show; kept by the server for whoever is signed in (or the screen).
void rds_profile(int profile);
// Launches or ends the emergency warning; called only once a person confirmed it. The server checks who asks.
void ews(bool start);
Snapshot snapshot(std::uint64_t now_ms);
// The newest level of this meter from the level stream, while it is fresh.
std::optional<live::Meter> live_level(const std::string& id, std::uint64_t now_ms);

}  // namespace synwave::hmi::net
