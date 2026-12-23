// =============================================================================
// SYNWAVE - main/ui.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The screens, drawn with LVGL 9. It reaches no hardware and no network: it shows a Model and calls Actions, so that
// the firmware and the screen simulator run the same code. Call every method from the task that owns LVGL.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "led_effects.hpp"
#include "lvgl.h"
#include "server_client.hpp"
#include "settings.hpp"
#include "tech_code.hpp"

namespace synwave::hmi {

enum class Page { Status, Network, Server, Settings, Update, About };

struct Network {
    std::string ssid;
    int rssi = 0;
    bool secure = false;
};

enum class UpdatePhase { Idle, Checking, UpToDate, Available, Downloading, Ready, Failed, Waiting };

struct Model {
    Settings settings;  // the password and the token are not read by the screen
    bool token_saved = false;
    bool linked = false;
    EquipmentState state = EquipmentState::Unknown;
    NetMute mute = NetMute::None;
    bool can_mute = false;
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
};

struct Actions {
    std::function<void()> mute;
    std::function<void(int)> set_language;
    std::function<void(int)> set_theme;
    std::function<void(int)> set_brightness;
    std::function<void()> scan;
    std::function<void(const std::string&, const std::string&)> join;
    std::function<void()> forget;
    std::function<void(const std::string&, const std::string&)> set_server;  // an empty token keeps the saved one
    std::function<void(bool)> set_allow_http;
    std::function<void(Source)> set_source;
    std::function<void(bool)> set_update_github;
    std::function<void(bool)> set_update_package;
    std::function<void()> check_update;
    // True when the code is right: the next install_update is allowed, once.
    std::function<CodeResult(const std::string&)> check_code;
    std::function<CodeResult(const std::string&, const std::string&)> set_code;  // current (empty the first time), new
    std::function<void()> install_update;
    std::function<void(bool)> receive;  // true: open the door for a package
};

class Ui {
public:
    Ui(Model model, Actions actions);
    // Builds the screen on the active display.
    void start();
    // Shows what changed.
    void update(const Model& model);
    void show(Page page);
    // The question shown before a mute or an install, for the pictures of the simulator.
    void ask(bool mute);
    // The keypad: to authorise an installation, or (define) to set or change the code.
    void ask_code(bool define);

private:
    static void on_event(lv_event_t* event);
    void rebuild();
    void show_link();
    void build_page();
    void build_status();
    void build_network();
    void build_server();
    void build_settings();
    void build_update();
    void build_about();
    lv_obj_t* label(lv_obj_t* parent, const std::string& text, int size, std::uint32_t color);
    lv_obj_t* button(lv_obj_t* parent, const std::string& text, std::function<void()> action, std::uint32_t fill,
                     std::uint32_t ink);
    lv_obj_t* row(lv_obj_t* parent);
    lv_obj_t* toggle(lv_obj_t* parent, const std::string& text, bool on, std::function<void(bool)> action);
    lv_obj_t* field(lv_obj_t* parent, const std::string& value, bool secret, std::size_t limit);
    void bind(lv_obj_t* object, lv_event_code_t code, std::function<void(lv_obj_t*)> handler);
    void keyboard_for(lv_obj_t* textarea);
    void close_dialog();
    void submit_code(bool define);
    const char* tr(int id) const;
    std::string page_key() const;

    Model model_;
    Actions actions_;
    Page page_ = Page::Status;
    std::string key_;  // what the page shown was built from
    lv_obj_t* content_ = nullptr;
    lv_obj_t* link_label_ = nullptr;
    lv_obj_t* keyboard_ = nullptr;
    lv_obj_t* dialog_ = nullptr;
    lv_obj_t* code_fields_[3] = {nullptr, nullptr, nullptr};  // current or only, new, repeated
    lv_obj_t* code_note_ = nullptr;
    lv_obj_t* url_field_ = nullptr;
    lv_obj_t* token_field_ = nullptr;
    std::vector<std::function<void(lv_obj_t*)>*> handlers_;
    std::vector<std::function<void(lv_obj_t*)>*> fixed_handlers_;
    bool building_fixed_ = false;
    std::string join_ssid_;
};

}  // namespace synwave::hmi
