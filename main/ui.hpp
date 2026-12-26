// =============================================================================
// SYNWAVE - main/ui.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The screens, drawn with LVGL 9 (ui.cpp; the pages that only show the server are in ui_data.cpp). It reaches no hardware and no network: it shows a Model and calls Actions, so that
// the firmware and the screen simulator run the same code. Call every method from the task that owns LVGL.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "clock_view.hpp"
#include "config_form.hpp"
#include "dab_network.hpp"
#include "detail.hpp"
#include "editing.hpp"
#include "ews.hpp"
#include "extras.hpp"
#include "languages.hpp"
#include "led_effects.hpp"
#include "lists.hpp"
#include "link_reason.hpp"
#include "audio_link.hpp"
#include "audio_view.hpp"
#include "live_levels.hpp"
#include "lvgl.h"
#include "menu.hpp"
#include "monitor.hpp"
#include "phone_link.hpp"
#include "preflight.hpp"
#include "processor_view.hpp"
#include "screen_text.hpp"
#include "server_client.hpp"
#include "settings.hpp"
#include "settings_file.hpp"
#include "streams.hpp"
#include "tech_code.hpp"

namespace synwave::hmi {

// The letters of a language in the three sizes (0 small, 1 medium, 2 large).
const lv_font_t* screen_font(int language, int size);

// What is asked before it is done. Install, Restart, Reset and PlainHttp also need the technician code first. Write and
// Source need a person signed in (or the technician code where the server has no PIN sign in). Arm and ClearFault are
// only offered to a person signed in.
enum class Question { Mute, Stop, Install, Restart, Reset, PlainHttp, Write, RenewHoldover, Source, Arm, ClearFault, Streams, ChainNetwork, Tune, Analyzer, Edit, EnableEdit, EwsStart, EwsStop, EwsAllow, CardImport, CardPasswords, Phones, Processor, Clock };

// The microSD card section of the settings page.
struct CardView {
    int serial = 0;  // goes up with each thing to say
    bool busy = false;
    Text note = Text::count;  // of the last operation; count: nothing to say
    bool failed = false;
    std::shared_ptr<const card::Loaded> preview;  // a file that waits to be applied
};

struct Network {
    std::string ssid;
    int rssi = 0;
    bool secure = false;
};

enum class UpdatePhase { Idle, Checking, UpToDate, Available, Downloading, Ready, Failed, Waiting };

// Pairing: reading the certificate of the server, then a person compares its fingerprint.
enum class PairPhase { Idle, Reading, Found, Failed };

// A change of the settings of the equipment sent to the server.
enum class WritePhase { Idle, Sending, Done, Refused };

struct Model {
    Settings settings;  // the password and the token are not read by the screen
    bool token_saved = false;
    PairPhase pairing = PairPhase::Idle;
    std::string pair_fingerprint;  // read and not yet confirmed
    bool linked = false;
    LinkWhy why = LinkWhy::None;  // why the server gives no data
    std::string why_detail;
    EquipmentState state = EquipmentState::Unknown;
    NetMute mute = NetMute::None;
    bool can_mute = false;
    bool can_stop = false;     // the token may ask the server to stop and disarm
    bool stop_failed = false;  // the server did not take the last request to mute or stop
    bool can_renew = false;    // the token may renew the time without a reference
    RenewNote renew_note = RenewNote::None;
    std::string wifi_address;
    std::string cable_text;
    std::vector<Network> networks;
    bool scanning = false;
    UpdatePhase update = UpdatePhase::Idle;
    std::string update_version;
    std::string update_reason;
    int update_percent = 0;
    std::string receive_code;  // shown while the screen waits for a package
    bool code_set = false;     // a technician code exists
    std::string version;
    std::string board;
    unsigned dropped_frames = 0;
    bool server_set = false;  // a network server is set up and may be read
    Details detail;           // what that server reports; not valid without a fresh answer
    bool audit_only = false;  // its token may not read the state
    std::uint64_t uptime_s = 0;
    unsigned free_kb = 0;
    bool can_restart = false;  // not while a new version is still on trial
    bool may_configure = false;  // what the token may write
    bool may_programme = false;
    WritePhase write = WritePhase::Idle;
    std::string write_why;  // why the server refused; empty: it did not answer
    std::string user;       // signed in with a PIN; empty: nobody
    bool can_sign_in = false;  // a server over HTTPS is set up
    AccountNote account = AccountNote::None;
    bool pin_mode = false;  // the server asks for a person signed in to change anything
    bool air_on = false;    // and lets such a person arm from the screen
    bool may_air = false;   // the person signed in may arm and transmit
    bool may_ack = false;
    bool may_clear = false;
    std::uint32_t idle_s = kIdleSeconds;  // without anybody at the screen ends the session
    WritePhase order = WritePhase::Idle;  // of the last order to arm, confirm, acknowledge or clear
    std::string order_why;
    CardView card;
    int commissioned = -1;  // -1 not said, 0 never set up, 1 set up
    int modes = -1;         // what the transmitter is switched on for (core/menu.hpp), -1 not said
    std::shared_ptr<const FactoryProfile> profile;  // what the factory made it for; null: everything
    HistoryView history;    // of the chart asked for
    AnalyzerView analyzer;  // while its tab is open
    StreamsView streams;    // while the streaming tab or the alarms page is open
    WritePhase streams_write = WritePhase::Idle;  // of the last order that changes the multiplex
    std::string streams_code, streams_field;      // why it was refused
    ChainNetworkView chain_network;               // while the outputs of the DAB page are open
    WritePhase chain_write = WritePhase::Idle;    // of the last network order of the DAB chain
    edit::Answer chain_answer;
    WritePhase tune_write = WritePhase::Idle;     // of the last order to tune the analyzer
    int rds_profile = 3;          // how much of the RDS editor is shown (kRdsProfiles)
    ReceptionView reception;      // while the outputs of the DAB page are open
    CalibrationView calibration;  // while the analyzer tab is open
    ProgramsView programs;        // while the system page is open
    EwsView ews;                  // while the alarms page is open and EWS from the screen is on
    WritePhase ews_write = WritePhase::Idle;  // of the last order of the warning
    std::string ews_why;
    PreflightView preflight;      // while the transmitter page is open
    ProcessorView processor;      // while the audio processor page is open
    WritePhase processor_write = WritePhase::Idle;  // of the last change of the audio processor
    std::string processor_code;   // why it was refused
    AudioView audio;              // while the listen and meters page is open
    bool audio_offered = false;   // the computer on the cable passes sound
    ListenState listen;           // what the loudspeaker is asked to play
    Notices notices;        // while the alarms page is open
    PowerView power;        // output level, while the amplifier page is open
    bool may_change = false;  // the permission to configure itself: RDS, timetables, multiplex, tuner
    std::shared_ptr<const edit::RdsDoc> rds;  // while its page is open
    std::shared_ptr<const edit::SourcesDoc> sources;
    std::shared_ptr<const edit::LevelDoc> level;
    WritePhase edit_write = WritePhase::Idle;  // of the last change of RDS or of the level timetable
    edit::Answer edit_answer;
    ListState list_state = ListState::Idle;  // of the list the open page shows
    ListPage list;
    bool list_usb = false;  // it comes over the USB link, where nothing is changed
    PhoneView phone;        // the paired phones, over the USB link
    ClockView clock;        // of the computer
    int clock_minute = -1;  // of the day, in the zone; -1: there is no time to show
    std::shared_ptr<const std::vector<std::string>> zones;
    WritePhase clock_write = WritePhase::Idle;  // of the last change of the clock
};

struct Actions {
    std::function<void()> mute;
    std::function<void()> stop;
    std::function<void()> renew_holdover;  // once confirmed
    // A setting of the equipment (`literal` is its value as JSON writes it), or with an empty key the values before the last
    // change. Allowed once by check_code, like install_update.
    std::function<void(const std::string& key, const std::string& literal, long long generation, bool confirm)> write;
    std::function<void(int)> watch;  // what the open page needs read: 0 nothing more, 1 FM, 2 DAB
    std::function<void(int)> set_language;
    std::function<void(int)> set_theme;
    std::function<void(int)> set_brightness;
    std::function<void()> scan;
    std::function<void(const std::string&, const std::string&)> join;
    std::function<void()> forget;
    std::function<void(const std::string&, const std::string&)> set_server;  // an empty token keeps the saved one
    std::function<void(bool)> set_allow_http;
    std::function<void()> pair_read;        // read the certificate of the server set
    std::function<void(bool)> pair_answer;  // true: it is the one of the server, keep it
    std::function<void(Source)> set_source;
    std::function<void(bool)> set_update_github;
    std::function<void(bool)> set_update_package;
    std::function<void()> check_update;
    // True when the code is right: the next install_update is allowed, once.
    std::function<CodeResult(const std::string&)> check_code;
    std::function<CodeResult(const std::string&, const std::string&)> set_code;  // current (empty the first time), new
    std::function<void()> install_update;
    std::function<void(bool)> receive;  // true: open the door for a package
    std::function<void()> restart;      // allowed once by check_code, like install_update and plain HTTP on
    std::function<void()> reset;        // the settings go back to their defaults; the technician code stays
    std::function<void(ListKind, std::size_t)> open_list;  // what the open page lists, from which row
    // Once confirmed, and as write: a person signed in or check_code just before.
    std::function<void(const std::string& program, const std::string& source)> select_source;
    // An order that changes the multiplex of streaming stations; once confirmed, and as write.
    std::function<void(const std::string& path, const std::string& body)> stations;
    // The network settings of the DAB chain; once confirmed, and as write.
    std::function<void(const NetSettings&)> chain_network;
    // Where the receiver of the analyzer listens; once confirmed, and as write. Reception only.
    std::function<void(const std::string& body)> tune;
    // Limits or parts of the RF analyzer, by their route; once confirmed. Nothing on the transmitter moves.
    std::function<void(const std::string& path, const std::string& body)> analyzer;
    std::function<void(bool on)> set_analyzer_screens;
    std::function<void(bool on)> set_live_meters;
    std::function<void(bool on)> set_menu_all;  // every page, whatever is switched on
    std::function<void(bool on)> set_ews;  // whether the warning may be launched from the screen
    // The microSD card: the switches of the screen and the copy of the settings. A passphrase is empty for a copy
    // without passwords. Loading only reads; card_apply changes what the preview showed.
    std::function<void(bool on)> set_card;
    std::function<void(bool on)> set_card_passwords;
    std::function<void(const std::string& passphrase)> card_export;
    std::function<void(const std::string& passphrase)> card_import;
    std::function<void()> card_apply;
    std::function<void()> card_cancel;
    // Once confirmed, and as write. The server decides.
    std::function<void(bool start)> ews;
    std::function<void(int)> set_rds_profile;
    // The newest level of the stream of this meter (live_levels.hpp); nothing when the stream does not say.
    std::function<std::optional<live::Meter>(const std::string& id)> live_level;
    // A change of RDS or of the level timetable; once confirmed, and as write.
    std::function<void(const edit::Change&)> edit;
    std::function<void(int what, bool on)> set_editing;  // what may be changed from the screen (Editing)
    std::function<void(const std::string& user, const std::string& pin)> sign_in;
    std::function<void()> sign_out;
    // `code` is the one-time code of a person with two-step sign in; empty for the others.
    std::function<void(const std::string& user, const std::string& password, const std::string& pin, const std::string& code)> set_pin;
    // Once a person signed in asked for it (and confirmed it, to arm or to clear; held the button, to transmit).
    std::function<void(const Order&)> order;
    std::function<void()> set_setup_offered;  // the setup assistant opened by itself
    std::function<void(const HistoryAsk&)> watch_history;  // which chart the history page shows
    std::function<void(int)> set_setup_step;
    // Which unit of the audio processor the meters are of, and one change of it; once confirmed.
    std::function<void(const std::string& unit)> processor_unit;
    std::function<void(const std::string& path, const std::string& body)> processor;
    // Listen and meters: the source whose levels are read, the point to hear (empty: stop) and how loud.
    std::function<void(const std::string& source)> audio_source;
    std::function<void(const std::string& source, const std::string& point)> listen;
    std::function<void(int volume)> volume;
    // The paired phones: the switch of this screen, the pairing window and removing one ("all": every one).
    std::function<void(bool on)> phone_access;
    std::function<void(bool open)> phone_window;
    std::function<void(const std::string& id)> phone_revoke;
    // A change of the time zone or of the internet time, as the JSON of what changes.
    std::function<void(const std::string& parameters)> clock;
};

class Ui {
public:
    Ui(Model model, Actions actions);
    // Builds the screen on the active display.
    void start();
    // Shows what changed.
    void update(const Model& model);
    void show(Page page);
    Page page() const { return page_; }
    // The first page with all the readings instead of the gauges.
    void show_status(bool all);
    // The second part of the network page: the source of the data and the server.
    void show_server(bool server);
    // A part of the page of the amplifier and the power.
    void show_power(std::size_t part);
    // A part of the FM page (signal, audio, RDS) and of the DAB page (multiplex, services, outputs).
    void show_fm(std::size_t tab);
    void show_dab(std::size_t tab);
    // The part of the analyzer tab shown: 0 overview, 1 spectrum mask, then for DAB constellation, impulse response,
    // transmitters and limits; for FM the limits are 2.
    void show_rf(std::size_t part);
    // The stations (false) or the audio inputs (true) on the page of the stations.
    void show_stations(bool inputs);
    // The multiplex of streaming stations, the third tab of that page.
    void show_streams();
    // A part of the RDS page (data, station name, messages, timetable, sources).
    void show_rds(std::size_t tab);
    // The windows of the multiplex: a station (id below 0 adds one), its name and the saved ones.
    void station_window(int id);
    void ensemble_window();
    void switches_window();
    void leveller_window();
    void saved_window();
    // The network settings of the multiplex of the stations, or of the DAB chain, as a draft that starts from those in
    // use, and the windows of one destination and one encoder input of it (past the end adds one).
    void network_open(bool chain);
    void network_window();
    void destination_window(std::size_t at);
    void input_window(std::size_t at);
    // The window that signs a person in, or sets their PIN.
    void account_window(bool set);
    // The chart of one of the main quantities (kMainQuantities) over one of the spans (kHistorySpans).
    void show_history(std::size_t quantity, std::size_t span);
    // A group of the settings of the equipment, by its place in the tabs (the last one is the alarm limits).
    void show_config(std::size_t group);
    // The window that changes one setting of the group shown, by its place in the list.
    void edit_setting(std::size_t field);
    // The question shown before an order.
    void ask(Question question);
    // The keypad that authorises a protected order.
    void ask_code(Question next);
    // The keypad that sets or changes the code.
    void define_code();
    // The page of the paired phones (ui_phone.cpp).
    void phone_window();
    void close_phones() { close_dialog(); }
    // The window of the clock (ui_clock.cpp).
    void clock_window();

private:
    std::string clock_key() const;
    void clock_refresh();
    void clock_show_time();
    void clock_order(const std::string& parameters);
    static bool dropdown_open(lv_obj_t* parent);
    std::string clock_shown_;   // empty while the window of the clock is closed
    std::string clock_region_;  // chosen and waiting for the place
    lv_obj_t* clock_now_ = nullptr;
    lv_obj_t* clock_state_ = nullptr;
    lv_obj_t* clock_button_ = nullptr;
    lv_obj_t* clock_mark_ = nullptr;
    std::string phone_key() const;
    void phone_refresh();
    std::string phone_shown_;   // empty while the page of the phones is closed
    std::string phone_remove_;  // the phone whose removal waits for the second touch
    lv_obj_t* phone_left_ = nullptr;
    static void on_event(lv_event_t* event);
    void rebuild();
    void show_link();
    void build_page();
    void build_status();
    void build_transmitter();
    void build_power();
    void build_output_level();
    void build_fm();
    void build_dab();
    void build_config();
    void build_outputs();
    // The audio processor (ui_processor.cpp).
    void build_processor();
    void processor_meters(const ProcessorUnit& unit);
    void processor_stage(const ProcessorUnit& unit, const ProcessorStage& stage, bool may);
    void processor_choose(bool fm, int channel);
    void processor_order(const std::string& path, const std::string& body);
    // Listen and meters (ui_audio.cpp).
    void build_audio();
    void audio_choose(const std::string& source);
    std::string audio_key() const;
    void view_selector(lv_obj_t* parent);
    lv_obj_t* symbol_button(lv_obj_t* parent, const char* symbol, bool on, std::function<void()> run, bool chosen = false);
    std::string processor_key() const;
    void moving(std::function<void()> draw);  // drawn now and with every reading
    std::vector<Field> config_fields() const;
    void submit_setting(const Field& field, const std::string& typed);
    void wave_tabs(const std::vector<Text>& names, std::size_t shown, std::function<void(std::size_t)> open);
    std::size_t channel_tabs(const std::vector<int>& numbers);
    void wave_head(bool fm, std::size_t at);
    void fm_hero(std::size_t at);
    const lv_font_t* font_of_screen(int size) const;
    void wave_cards(bool fm, std::size_t at, std::size_t tab);
    void spectrum(std::size_t at);
    void build_alarms();
    void build_ews();
    void build_preflight();
    void build_about();
    // The first page, the groups of the menu and the path of the signal (ui_home.cpp).
    void build_signal();
    void build_group(Page group);
    void gauge(lv_obj_t* parent, std::size_t index);
    void audio_meters(lv_obj_t* parent);
    void trend_card(lv_obj_t* parent);
    void sample_trend();
    void all_pages_switch();
    Offer offer(Page page) const { return page_offer(page, model_.profile.get(), model_.modes, model_.settings.menu_all); }
    bool shows(Page page) const { return offer(page) == Offer::Shown; }
    // The multiplex of streaming stations is of DAB and the factory may leave it out on its own.
    Offer streaming_offer() const {
        return offer_of(model_.profile == nullptr || model_.profile->features.dab_streaming, kModeDab, model_.modes,
                        model_.settings.menu_all);
    }
    lv_obj_t* icon_button(lv_obj_t* parent, const char* symbol, const std::string& value, std::function<void()> action,
                          std::uint32_t fill, std::uint32_t ink);
    void alarm_link(lv_obj_t* parent, const AlarmRow& alarm);
    void build_stations();
    void build_streams();
    // RDS, the output level and their editors (ui_edit.cpp).
    void build_rds();
    void build_level();
    void build_editing_switches();
    // The microSD card (ui_card.cpp).
    void build_card();
    void card_window();
    void card_changed();
    void rds_data(const std::shared_ptr<const edit::RdsDoc>& doc);
    void rds_name(const std::shared_ptr<const edit::RdsDoc>& doc);
    void rds_messages(const std::shared_ptr<const edit::RdsDoc>& doc);
    void rds_schedule(const std::shared_ptr<const edit::RdsDoc>& doc);
    void rds_sources(const std::shared_ptr<const edit::RdsDoc>& doc);
    void rds_two(const std::shared_ptr<const edit::RdsDoc>& doc);
    void rds_change(const std::shared_ptr<const edit::RdsDoc>& doc, const std::function<void(edit::Value&)>& alter);
    void rds_text(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key, std::size_t limit);
    void rds_number(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key);
    void rds_flag(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key);
    void rds_feature(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, Text name, const char* key, bool without);
    void frame_window(const std::shared_ptr<const edit::RdsDoc>& doc, std::size_t at);
    void message_window(const std::shared_ptr<const edit::RdsDoc>& doc, std::size_t at);
    void preset_chips(lv_obj_t* parent, const std::shared_ptr<const edit::RdsDoc>& doc, const std::string& now, bool may,
                      std::function<void(const std::string&)> choose);
    void slot_rows(const edit::Value& table, bool dated, bool level, bool may,
                   std::function<void(std::size_t, const edit::Slot*)> change, std::function<void(std::size_t)> open);
    void slot_window(const edit::Slot& start, bool level, const std::vector<std::string>& values,
                     std::function<void(const edit::Slot&)> accept);
    void level_change(const std::shared_ptr<const edit::LevelDoc>& doc, const std::function<void(edit::Value&)>& alter);
    void send_change(edit::Target target, long long revision, const edit::Value& value);
    void value_window(const std::string& title, const std::string& value, std::size_t limit, bool number,
                      std::function<void(const std::string&)> accept);
    void edit_note();
    void edit_reason(Editing what);
    bool may_edit(Editing what) const;
    std::string refusal_words(const edit::Answer& answer) const;
    std::string write_words(const std::optional<double>& limit) const;
    void data_text(lv_obj_t* object);
    lv_obj_t* wrapped(lv_obj_t* parent, const std::string& value, std::uint32_t color);
    lv_obj_t* edit_button(lv_obj_t* parent, const std::string& words, bool on, std::function<void()> run, bool chosen = false);
    lv_obj_t* edit_row(lv_obj_t* parent, const std::string& name, const std::string& value, bool is_data = false);
    void switch_row(lv_obj_t* parent, const std::string& name, bool on, bool may, std::function<void(bool)> change);
    void meter(lv_obj_t* parent, std::function<const StreamStation*()> of, bool right,
               std::vector<std::function<void()>>& into, int width, std::function<std::string()> live_id = {});
    bool streams_writable() const;
    void stations_order(const std::string& path, const std::string& body, Text question);
    void move_station(std::size_t at, int step);
    lv_obj_t* editor_window(const std::string& title, std::function<void()> accept);
    lv_obj_t* editor_field(lv_obj_t* body, int cell, const std::string& name, const std::string& value, std::size_t limit, bool number);
    lv_obj_t* editor_choice(lv_obj_t* body, int cell, const std::string& name, const std::string& options, int chosen);
    void editor_keys(lv_obj_t* body, lv_obj_t* input, bool number);
    void hide_editor_keys(lv_obj_t* body);
    void submit_station();
    void stream_check(lv_obj_t* body, int lower);
    void fill_modes(const StreamStation& was);
    void build_chain_network();
    void build_reception();
    void build_calibration();
    void build_programs();
    void network_summary(lv_obj_t* parent, const NetSettings& net);
    void network_save();
    void waterfall();
    std::string station_alarm_words(const StationAlarm& alarm) const;
    void build_setup();
    void build_account();
    void build_air();
    void build_history();
    void build_analyzer(bool dab);
    void build_tuner(bool dab);
    // The analyzer tab: its parts and what each one draws (ui_rf.cpp).
    void build_rf(bool dab);
    static std::string rf_key(const AnalyzerView& a, std::size_t part);
    bool rf_ready(bool dab);
    void rf_mask(bool dab);
    void rf_constellation();
    void rf_impulse();
    void rf_transmitters();
    void rf_limits(bool dab);
    void rf_check(const rf::Check& check, bool may);
    void rf_parts(bool dab, bool may);
    void rf_order(const char* path, const std::string& body);
    lv_obj_t* rf_card(Text title);
    void rf_legend(lv_obj_t* parent, std::uint32_t color, Text words);
    void build_notices();
    int watched() const;
    void order_note();
    void hold_button(lv_obj_t* parent, const std::string& text, std::function<void()> action);
    void offer_setup();
    void list_rows(ListKind kind);
    void open_list(std::size_t offset);
    ListKind page_list() const;
    void protect(Question next);
    void submit_account(bool set);
    void build_network();
    void build_wifi();
    void build_server();
    void build_system();
    void build_settings();
    void build_update();
    void code_line(lv_obj_t* parent);
    void keypad(bool define, Question next);
    // False, with the reason on the page, when there is nothing of the server to show.
    bool server_page();
    std::string why_words() const;  // why there is no data, with the figure that helps; empty when there is no cause to name
    // What changes with every reading: its label is written again without rebuilding the page, so that a press is never
    // lost under a finger.
    void live(lv_obj_t* object, std::function<std::pair<std::string, std::uint32_t>()> read);
    void refresh_live();
    void build_tiles();
    void reading_tile(lv_obj_t* parent, const char* id, Text short_name);
    void menu_item(lv_obj_t* menu, Page page);
    void build_menu(lv_obj_t* screen);
    void reading_box(lv_obj_t* parent, const Reading& reading);
    lv_obj_t* card(const std::string& title, std::uint32_t edge);
    void line(lv_obj_t* parent, const std::string& name, const std::string& value, std::uint32_t color);
    void note(const std::string& value, std::uint32_t color);
    lv_obj_t* label(lv_obj_t* parent, const std::string& text, int size, std::uint32_t color);
    lv_obj_t* button(lv_obj_t* parent, const std::string& text, std::function<void()> action, std::uint32_t fill,
                     std::uint32_t ink);
    lv_obj_t* row(lv_obj_t* parent);
    lv_obj_t* toggle(lv_obj_t* parent, const std::string& text, bool on, std::function<void(bool)> action);
    lv_obj_t* field(lv_obj_t* parent, const std::string& value, bool secret, std::size_t limit);
    void bind(lv_obj_t* object, lv_event_code_t code, std::function<void(lv_obj_t*)> handler);
    void sign(lv_obj_t* button, const char* symbol, bool alone);
    static void on_sign(lv_event_t* event);
    void show_tip(lv_obj_t* button);
    void hide_tip();
    lv_obj_t* tip_ = nullptr;  // the words of the sign a finger is held on
    void keyboard_for(lv_obj_t* textarea);
    // The button that shows and hides what a secret field holds.
    lv_obj_t* eye(lv_obj_t* parent, lv_obj_t* textarea);
    void build_pairing();
    void close_dialog();
    void submit_code(bool define, Question next);
    const char* tr(int id) const;
    std::string page_key() const;

    Model model_;
    Actions actions_;
    Page page_ = Page::Status;
    std::string key_;  // what the page shown was built from
    std::vector<std::function<void()>> live_;
    std::vector<std::function<void()>> dialog_live_;  // of the window that is open, gone with it
    lv_obj_t* content_ = nullptr;
    lv_obj_t* link_button_ = nullptr;
    lv_obj_t* state_chip_ = nullptr;
    lv_obj_t* state_dot_ = nullptr;
    lv_obj_t* state_label_ = nullptr;
    lv_obj_t* stop_bar_ = nullptr;
    lv_obj_t* simulated_badge_ = nullptr;  // the only notice of simulated data
    lv_obj_t* keyboard_ = nullptr;
    std::optional<double> tune_hz_, tune_span_, tune_gain_;  // changed on the tuner and not sent yet
    lv_obj_t* dialog_ = nullptr;
    lv_obj_t* code_fields_[3] = {nullptr, nullptr, nullptr};  // current or only, new, repeated
    lv_obj_t* code_note_ = nullptr;
    lv_obj_t* url_field_ = nullptr;
    lv_obj_t* token_field_ = nullptr;
    lv_obj_t* http_switch_ = nullptr;
    bool server_tab_ = false;
    std::size_t power_part_ = 0;
    std::size_t fm_tab_ = 0;
    std::size_t dab_tab_ = 0;
    std::size_t rf_part_ = 0;  // of the analyzer tab
    bool processor_fm_ = true;  // which audio processor its page shows
    int processor_channel_ = 1;
    std::string audio_source_;
    int meters_view_ = 0;  // 0: input and output; 1: input; 2: output
    int volume_ = 40;      // of the loudspeaker, not kept
    std::vector<std::uint16_t> constellation_pixels_;  // of the canvas of the constellation
    std::size_t channel_ = 0;  // of the FM and DAB pages
    std::size_t config_group_ = 0;
    int config_channel_ = 1;
    bool status_all_ = false;
    float gauge_top_ = 100.0f;                // of the forward power; only grows
    std::array<std::int32_t, 60> trend_{};    // forward power as this screen saw it
    std::size_t trend_count_ = 0;
    std::uint32_t trend_at_ = 0;
    bool inputs_tab_ = false;
    bool streams_tab_ = false;
    Text pending_question_ = Text::mx_q_apply;
    StreamStation editing_;  // as it was when its window opened
    lv_obj_t* station_fields_[8] = {};
    lv_obj_t* station_choices_[4] = {};
    lv_obj_t* station_enabled_ = nullptr;
    lv_obj_t* station_verify_ = nullptr;  // certificate check of the station; null when the service has no switch
    lv_obj_t* station_modes_ = nullptr;  // the channel mode, when the service takes one
    lv_obj_t* station_encoder_ = nullptr;  // the encoder, when the service offers a choice
    lv_obj_t* station_leveller_ = nullptr;  // the loudness leveller, when the service has a choice
    std::vector<std::string> leveller_list_;  // the lines of that choice after the first one
    std::vector<std::string> mode_list_;
    lv_obj_t* station_external_[3] = {nullptr, nullptr, nullptr};  // transport, address, port
    NetSettings net_draft_;     // what the network windows change before it is sent
    bool net_chain_ = false;    // the draft is of the DAB chain, else of the stations
    lv_obj_t* dialog_keys_ = nullptr;
    std::vector<std::uint16_t> waterfall_pixels_;  // of the canvas of the analyzer
    long long waterfall_drawn_ = -1;
    std::size_t list_offset_ = 0;
    lv_obj_t* mute_bar_ = nullptr;
    lv_obj_t* account_fields_[4] = {nullptr, nullptr, nullptr, nullptr};  // user, password, PIN, one-time code
    bool holding_ = false;  // a finger is on the button that is held to transmit: the page is not rebuilt
    lv_obj_t* account_note_ = nullptr;
    std::size_t config_quantity_ = 0;  // whose alarm limits are shown
    std::size_t history_quantity_ = 0;
    std::size_t history_span_ = 0;
    std::size_t rds_tab_ = 0;
    // What waits for the technician code and the confirmation.
    edit::Change pending_change_;
    int pending_editing_ = 0;
    std::string pending_key_;
    std::string pending_literal_;
    Apply pending_apply_ = Apply::Live;
    lv_obj_t* edit_field_ = nullptr;
    lv_obj_t* edit_note_ = nullptr;
    std::vector<std::function<void(lv_obj_t*)>*> handlers_;
    std::vector<std::function<void(lv_obj_t*)>*> fixed_handlers_;
    bool building_fixed_ = false;
    std::string join_ssid_;
    lv_obj_t* card_pass_ = nullptr;
    std::string card_passphrase_;  // typed for the operation that waits for its question
    int card_seen_ = 0;
    lv_obj_t* card_dialog_ = nullptr;
};

}  // namespace synwave::hmi
