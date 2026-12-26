// =============================================================================
// SYNWAVE - main/app_main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "audio_out.h"
#include "board.h"
#include "driver/usb_serial_jtag.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "net.hpp"
#include "panel_app.hpp"
#include "sd_card.hpp"
#include "settings_file.hpp"
#include "phone.hpp"
#include "sdkconfig.h"
#include "splash.hpp"
#include "store.hpp"
#include "ui.hpp"
#include "update.hpp"
#include "wifi.h"

// The panel of the equipment carries an ESP32-P4 of revision 3.x; an image built for older revisions does not run on it.
#if defined(CONFIG_ESP32P4_SELECTS_REV_LESS_V3) || CONFIG_ESP32P4_REV_MIN_FULL < 300
#error "SYNWAVE-HMI must be built for ESP32-P4 revision 3.0 or later (delete sdkconfig and rebuild from sdkconfig.defaults)"
#endif

namespace {

using namespace synwave::hmi;

const char* const TAG = "synwave_hmi";

constexpr std::uint32_t kReadWaitMs = 20;
constexpr std::uint64_t kDrawEveryMs = 200;
constexpr std::uint64_t kConfirmAfterMs = 60000;
constexpr std::uint32_t kRestartDelayMs = 500;

#if CONFIG_SYNWAVE_LCD_PANEL_OLD
constexpr const char* kBoard = "Guition JC1060P470C (ESP32-P4 rev 3), old panel";
#else
constexpr const char* kBoard = "Guition JC1060P470C (ESP32-P4 rev 3), new panel";
#endif

// The native USB port (USB Serial/JTAG), the link with the compute module. The console stays on UART0.
class UsbPort final : public SerialPort {
public:
    bool open() {
        usb_serial_jtag_driver_config_t config = {};
        config.rx_buffer_size = 32768;  // the answers of the pages come in many frames, one after another
        config.tx_buffer_size = 16384;
        return usb_serial_jtag_driver_install(&config) == ESP_OK;
    }
    std::size_t read(char* data, std::size_t size, std::uint32_t wait_ms) override {
        const int got = usb_serial_jtag_read_bytes(data, static_cast<std::uint32_t>(size), pdMS_TO_TICKS(wait_ms));
        return got > 0 ? static_cast<std::size_t>(got) : 0;
    }
    // Waits 50 ms at most for room: without a reader the bytes are dropped.
    bool write(std::string_view data) override {
        for (std::size_t sent = 0; sent < data.size();) {
            const std::size_t piece = data.size() - sent < 1024 ? data.size() - sent : 1024;
            const int took = usb_serial_jtag_write_bytes(data.data() + sent, piece, pdMS_TO_TICKS(50));
            if (took <= 0) {
                return false;
            }
            sent += static_cast<std::size_t>(took);
        }
        return true;
    }
};

std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time() / 1000); }

std::mutex g_lock;  // guards the settings and the list of networks
Settings g_settings;
std::vector<Network> g_networks;
bool g_scanning = false;
PairPhase g_pair = PairPhase::Idle;  // guarded by g_lock, like the two below
std::string g_pair_url;
std::string g_pair_fingerprint;
std::atomic<bool> g_usb_mute{false};
std::mutex g_usb_lock;  // guards the USB link (PanelApp) and g_usb_view
PanelView g_usb_view;
PhoneRelay g_phones;  // the paired phones: it has its own lock
AudioChannel g_audio;  // listening: it has its own lock
std::atomic<int> g_volume{40};
std::atomic<bool> g_on_air{false};
std::mutex g_code_lock;
CodeGate g_code;  // the technician code, guarded by g_code_lock

// Saved at once: a count of wrong tries must not be lost by switching off.
void keep_code() {
    if (g_code.changed() && !store::save_code(g_code.record())) {
        ESP_LOGW(TAG, "the technician code could not be saved");
    }
}
ListKind g_open_list = ListKind::None;  // under g_lock, with the four below
std::size_t g_open_offset = 0;
bool g_list_asked = false;
ListPage g_usb_list;
ListState g_usb_list_state = ListState::Idle;
constexpr std::uint32_t kTouchEveryMs = 20000;  // while somebody is at the screen, the session is kept open
QueueHandle_t g_jobs = nullptr;  // slow work, one at a time, away from the drawing

bool later(std::function<void()> job) {
    auto* kept = new std::function<void()>(std::move(job));
    if (xQueueSend(g_jobs, &kept, 0) != pdTRUE) {
        delete kept;
        return false;
    }
    return true;
}

void work(void*) {
    for (;;) {
        std::function<void()>* job = nullptr;
        if (xQueueReceive(g_jobs, &job, portMAX_DELAY) == pdTRUE) {
            (*job)();
            delete job;
        }
    }
}

// Changes the settings, hands them to whoever uses them and saves them.
void change(const std::function<void(Settings&)>& edit) {
    Settings copy;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        edit(g_settings);
        copy = g_settings;
    }
    net::configure(copy);
    update::switches(copy.update_github, copy.update_package);
    board_backlight(copy.brightness);
    later([copy] {
        if (!store::save(copy)) {
            ESP_LOGW(TAG, "the settings could not be saved");
        }
    });
}

// One protected order for each right technician code, soon after it.
bool code_allows() {
    const std::lock_guard<std::mutex> lock(g_code_lock);
    return g_code.take(now_ms());
}

// What changes the equipment: a person signed in, or, only where the server has no PIN sign in, the technician code
// just before. The server has the last word.
bool may_write() {
    const net::Snapshot s = net::snapshot(now_ms());
    return !s.user.empty() || (!s.pin_mode && code_allows());
}

void join_saved() {
    std::string ssid;
    std::string password;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        ssid = g_settings.wifi_ssid;
        password = g_settings.wifi_password;
    }
    if (ssid.empty()) {
        wave_wifi_leave();
        return;
    }
    const esp_err_t error = wave_wifi_join(ssid.c_str(), password.c_str());
    if (error != ESP_OK) {
        ESP_LOGW(TAG, "Wi-Fi not started: %s", esp_err_to_name(error));
    }
}

void search() {
    static wifi_network_t list[20];
    const int count = wave_wifi_scan(list, 20);
    const std::lock_guard<std::mutex> lock(g_lock);
    g_networks.clear();
    for (int i = 0; i < count; ++i) {
        g_networks.push_back({list[i].ssid, list[i].rssi, list[i].secure != 0});
    }
    g_scanning = false;
}

// ---- the settings on the microSD card (core/settings_file.hpp) ----
CardView g_card;       // under g_lock, like the settings it was compared with
Settings g_card_base;  // under g_lock

void card_say(Text note, bool failed, std::shared_ptr<const card::Loaded> preview = nullptr) {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_card.busy = false;
    g_card.note = note;
    g_card.failed = failed;
    g_card.preview = std::move(preview);
    ++g_card.serial;
}

// False while another copy is being made or read.
bool card_begin() {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (!g_settings.card_enabled || g_card.busy) {
        return false;
    }
    g_card.busy = true;
    g_card.note = Text::count;
    g_card.preview.reset();
    ++g_card.serial;
    return true;
}

// What is said of a card that could not be opened.
Text card_fault(sdcard::Open opened) {
    if (opened == sdcard::Open::NoCard) return Text::card_no_card;
    return opened == sdcard::Open::Format ? Text::card_format : Text::card_unreadable;
}

Text card_word(card::Why why) {
    switch (why) {
        case card::Why::Family: return Text::card_family;
        case card::Why::Version: return Text::card_version;
        case card::Why::Damaged: return Text::card_damaged;
        case card::Why::NeedsPassphrase: return Text::card_needs_pass;
        case card::Why::WrongPassphrase: return Text::card_wrong_pass;
        case card::Why::Unchanged: return Text::card_unchanged;
        case card::Why::None: return Text::count;
        case card::Why::Invalid: break;
    }
    return Text::card_invalid;
}

__attribute__((noinline)) void card_export_job(const std::string& passphrase) {
    Settings copy;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        copy = g_settings;
    }
    std::uint8_t salt[card::kSaltBytes];
    std::uint8_t nonce[cardcrypto::kNonceBytes];
    esp_fill_random(salt, sizeof salt);
    esp_fill_random(nonce, sizeof nonce);
    const std::string text = card::export_text(copy, passphrase, salt, nonce);
    bool written = false;
    const sdcard::Open opened = sdcard::with_card([&](const std::string& root) {
        written = !text.empty() && card::write_file(root + card::kFileName, text);
    });
    if (opened != sdcard::Open::Ok) {
        card_say(card_fault(opened), true);
    } else if (!written) {
        card_say(Text::card_write_failed, true);
    } else {
        card_say(passphrase.empty() ? Text::card_exported : Text::card_exported_pass, false);
    }
}

__attribute__((noinline)) void card_import_job(const std::string& passphrase) {
    std::string text;
    card::Read read = card::Read::Failed;
    const sdcard::Open opened = sdcard::with_card([&](const std::string& root) { read = card::read_file(root + card::kFileName, text); });
    if (opened != sdcard::Open::Ok) {
        card_say(card_fault(opened), true);
        return;
    }
    if (read != card::Read::Ok) {
        card_say(read == card::Read::NoFile ? Text::card_no_file : (read == card::Read::TooBig ? Text::card_invalid : Text::card_unreadable), true);
        return;
    }
    Settings base;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        base = g_settings;
        g_card_base = base;
    }
    auto loaded = std::make_shared<card::Loaded>(card::load(base, text, passphrase));
    if (loaded->why != card::Why::None) {
        card_say(card_word(loaded->why), loaded->why != card::Why::Unchanged);
        return;
    }
    card_say(Text::count, false, std::move(loaded));
}

void card_apply() {
    std::shared_ptr<const card::Loaded> preview;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        preview = g_card.preview;
    }
    if (preview == nullptr) {
        return;
    }
    bool applied = false;
    change([&](Settings& s) {
        if (card::same_settings(s, g_card_base)) {
            s = preview->next;
            g_pair = PairPhase::Idle;
            applied = true;
        }
    });
    if (!applied) {
        card_say(Text::card_changed_meanwhile, true);
        return;
    }
    later(join_saved);
    card_say(Text::card_imported, false);
}

Actions actions() {
    Actions a;
    a.set_card = [](bool on) {
        change([on](Settings& s) { s.card_enabled = on; });
        card_say(Text::count, false);
    };
    a.set_card_passwords = [](bool on) {
        bool set;
        {
            const std::lock_guard<std::mutex> lock(g_code_lock);
            set = g_code.is_set();
        }
        if (!on || !set || code_allows()) {
            change([on](Settings& s) { s.card_passwords = on; });
        }
    };
    a.card_export = [](const std::string& passphrase) {
        bool passwords;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            passwords = g_settings.card_passwords;
        }
        if (!passphrase.empty() && !passwords) {
            card_say(Text::card_secrets_off, true);
        } else if (!passphrase.empty() && !card::passphrase_usable(passphrase)) {
            card_say(Text::card_short_pass, true);
        } else if (card_begin()) {
            if (!later([passphrase] { card_export_job(passphrase); })) {
                card_say(Text::card_write_failed, true);
            }
        }
    };
    a.card_import = [](const std::string& passphrase) {
        bool set;
        {
            const std::lock_guard<std::mutex> lock(g_code_lock);
            set = g_code.is_set();
        }
        if ((!set || code_allows()) && card_begin()) {
            if (!later([passphrase] { card_import_job(passphrase); })) {
                card_say(Text::card_unreadable, true);
            }
        }
    };
    a.card_apply = [] { card_apply(); };
    a.card_cancel = [] { card_say(Text::count, false); };
    a.mute = [] {
        Source source;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            source = g_settings.source;
        }
        if (source == Source::Usb) {
            g_usb_mute = true;
        } else {
            net::mute();
        }
    };
    a.stop = [] { net::stop(); };
    a.renew_holdover = [] { net::renew_holdover(); };
    a.watch = [](int what) { net::watch(what); };
    a.watch_history = [](const HistoryAsk& ask) { net::history(ask); };
    a.open_list = [](ListKind kind, std::size_t offset) {
        const std::lock_guard<std::mutex> lock(g_lock);
        g_open_list = kind;
        g_open_offset = offset;
        g_list_asked = true;
    };
    a.select_source = [](const std::string& program, const std::string& source) {
        if (may_write()) {
            net::select_source(program, source);
        }
    };
    a.stations = [](const std::string& path, const std::string& body) {
        if (may_write()) {
            net::stations(path, body);
        }
    };
    a.chain_network = [](const NetSettings& wanted) {
        if (may_write()) {
            net::chain_network(wanted);
        }
    };
    a.edit = [](const edit::Change& wanted) {
        if (may_write()) {
            net::change(wanted);
        }
    };
    a.set_editing = [](int what, bool on) {
        change([what, on](Settings& s) { set_editing(s, static_cast<Editing>(what), on); });
    };
    a.tune = [](const std::string& body) {
        if (may_write()) {
            net::tune(body);
        }
    };
    a.analyzer = [](const std::string& path, const std::string& body) {
        if (may_write()) {
            net::analyzer(path, body);
        }
    };
    a.processor_unit = [](const std::string& unit) { net::processor_unit(unit); };
    a.audio_source = [](const std::string& source) { net::audio_source(source); };
    a.listen = [](const std::string& source, const std::string& point) { g_audio.listen(source, point, net::bearer()); };
    a.volume = [](int volume) { g_volume = volume; };
    a.processor = [](const std::string& path, const std::string& body) {
        if (may_write()) {
            net::processor(path, body);
        }
    };
    a.clock = [](const std::string& parameters) {
        // the zone and the internet time: the computer decides who may; the code, where one is set, was asked to open the window
        const net::Snapshot s = net::snapshot(now_ms());
        if (!s.pin_mode || !s.user.empty()) {
            net::clock(parameters);
        }
    };
    a.set_rds_profile = [](int profile) { net::rds_profile(profile); };
    a.ews = [](bool start) {
        if (may_write()) {
            net::ews(start);
        }
    };
    a.set_menu_all = [](bool on) {
        change([on](Settings& s) { s.menu_all = on; });
    };
    a.set_ews = [](bool on) {
        change([on](Settings& s) { s.ews_screen = on; });
    };
    a.set_live_meters = [](bool on) {
        change([on](Settings& s) { s.live_meters = on; });
    };
    a.live_level = [](const std::string& id) { return net::live_level(id, now_ms()); };
    a.set_analyzer_screens = [](bool on) {
        change([on](Settings& s) { s.analyzer_screens = on; });
    };
    a.sign_in = [](const std::string& user, const std::string& pin) { net::sign_in(user, pin); };
    a.sign_out = [] { net::sign_out(); };
    a.phone_access = [](bool on) { later([on] { phone::set_enabled(on); }); };
    a.phone_window = [](bool open) {
        if (open) {
            g_phones.open_window();
        } else {
            g_phones.close_window();
        }
    };
    a.phone_revoke = [](const std::string& id) { g_phones.revoke(id); };
    a.set_pin = [](const std::string& user, const std::string& password, const std::string& pin, const std::string& code) {
        net::set_pin(user, password, pin, code);
    };
    a.order = [](const Order& order) { net::order(order); };
    a.set_setup_offered = [] { change([](Settings& s) { s.setup_offered = true; }); };
    a.set_setup_step = [](int step) {
        change([step](Settings& s) { s.setup_step = step < 0 ? 0 : (step >= kSetupSteps ? kSetupSteps - 1 : step); });
    };
    a.write = [](const std::string& key, const std::string& literal, long long generation, bool confirm) {
        if (may_write()) {
            net::write(key, literal, generation, confirm);
        }
    };
    a.set_language = [](int v) { change([v](Settings& s) { s.language = v; }); };
    a.set_theme = [](int v) { change([v](Settings& s) { s.theme = v; }); };
    a.set_brightness = [](int v) { change([v](Settings& s) { s.brightness = clamp_brightness(v); }); };
    a.scan = [] {
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            if (g_scanning) {
                return;
            }
            g_scanning = true;
        }
        later(search);
    };
    a.join = [](const std::string& ssid, const std::string& password) {
        change([&](Settings& s) {
            s.wifi_ssid = ssid;
            s.wifi_password = password;
        });
        later(join_saved);
    };
    a.forget = [] {
        change([](Settings& s) {
            s.wifi_ssid.clear();
            s.wifi_password.clear();
        });
        later(join_saved);
    };
    a.set_server = [](const std::string& url, const std::string& token) {
        change([&](Settings& s) { set_server(s, url, token); });
    };
    a.pair_read = [] {
        std::string url;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            if (g_pair == PairPhase::Reading) {
                return;
            }
            url = g_settings.server_url;
            g_pair = PairPhase::Reading;
            g_pair_url = url;
            g_pair_fingerprint.clear();
        }
        later([url] {
            const std::string fingerprint = net::read_fingerprint(url);
            const std::lock_guard<std::mutex> lock(g_lock);
            if (g_pair == PairPhase::Reading && g_pair_url == url) {
                g_pair = fingerprint.empty() ? PairPhase::Failed : PairPhase::Found;
                g_pair_fingerprint = fingerprint;
            }
        });
    };
    // only what was read from the address still set, and only after a person compared it
    a.pair_answer = [](bool trusted) {
        std::string fingerprint;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            if (trusted && g_pair == PairPhase::Found && g_pair_url == g_settings.server_url) {
                fingerprint = g_pair_fingerprint;
            }
            g_pair = PairPhase::Idle;
        }
        if (!fingerprint.empty()) {
            change([&](Settings& s) { pair_server(s, fingerprint); });
        }
    };
    // on: the token may travel in clear, so it needs the code; off is always allowed
    a.set_allow_http = [](bool on) {
        if (!on || code_allows()) {
            change([on](Settings& s) { s.allow_plain_http = on; });
        }
    };
    a.restart = [] {
        // a version still on trial would be rolled back by a restart
        if (code_allows() && now_ms() > kConfirmAfterMs) {
            later([] {
                vTaskDelay(pdMS_TO_TICKS(kRestartDelayMs));
                esp_restart();
            });
        }
    };
    // the technician code is kept apart and stays
    a.reset = [] {
        if (code_allows()) {
            change([](Settings& s) { s = Settings(); });
            later(join_saved);
        }
    };
    a.set_source = [](Source v) { change([v](Settings& s) { s.source = v; }); };
    a.set_update_github = [](bool on) { change([on](Settings& s) { s.update_github = on; }); };
    a.set_update_package = [](bool on) { change([on](Settings& s) { s.update_package = on; }); };
    a.check_update = [] { later(update::check); };
    a.check_code = [](const std::string& code) {
        const std::lock_guard<std::mutex> lock(g_code_lock);
        const CodeResult result = g_code.unlock(code, now_ms());
        keep_code();
        return result;
    };
    a.set_code = [](const std::string& current, const std::string& next) {
        std::array<std::uint8_t, 16> salt{};
        esp_fill_random(salt.data(), salt.size());
        const std::lock_guard<std::mutex> lock(g_code_lock);
        const CodeResult result = g_code.define(current, next, salt, now_ms());
        keep_code();
        return result;
    };
    // nothing installs without a right technician code just before, nor while the equipment transmits
    a.install_update = [] {
        if (code_allows() && !g_on_air) {
            later(update::install);
        }
    };
    a.receive = [](bool open) { later([open] { update::receive(open); }); };
    return a;
}

UpdatePhase phase_of(update::Phase phase) {
    switch (phase) {
        case update::Phase::Checking: return UpdatePhase::Checking;
        case update::Phase::UpToDate: return UpdatePhase::UpToDate;
        case update::Phase::Available: return UpdatePhase::Available;
        case update::Phase::Downloading: return UpdatePhase::Downloading;
        case update::Phase::Ready: return UpdatePhase::Ready;
        case update::Phase::Failed: return UpdatePhase::Failed;
        case update::Phase::Waiting: return UpdatePhase::Waiting;
        default: return UpdatePhase::Idle;
    }
}

NetMute mute_of(MuteStatus status) {
    switch (status) {
        case MuteStatus::Pending:
        case MuteStatus::Accepted:
        case MuteStatus::InProgress: return NetMute::Pending;
        case MuteStatus::Completed: return NetMute::Confirmed;
        case MuteStatus::Rejected:
        case MuteStatus::Failed: return NetMute::Failed;
        case MuteStatus::Unconfirmed: return NetMute::Unconfirmed;
        default: return NetMute::None;
    }
}

Model model_of(const PanelView& usb, unsigned dropped) {
    Model m;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        m.settings = g_settings;
        m.networks = g_networks;
        m.scanning = g_scanning;
        m.card = g_card;
        if (g_pair_url == g_settings.server_url) {
            m.pairing = g_pair;
            m.pair_fingerprint = g_pair_fingerprint;
        }
    }
    m.token_saved = !m.settings.token.empty();
    m.settings.token.clear();
    m.settings.wifi_password.clear();
    net::Snapshot s = net::snapshot(now_ms());
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        m.server_set = net::usable(g_settings);
    }
    m.detail = std::move(s.detail);
    m.why = s.why;
    m.why_detail = std::move(s.why_detail);
    m.can_stop = s.may_mute;
    m.stop_failed = s.mute == NetMute::Failed;
    m.can_renew = s.may_arm;
    m.renew_note = s.renew_note;
    m.audit_only = s.audit_only;
    m.may_configure = s.may_configure;
    m.may_change = s.may_change;
    m.rds = std::move(s.rds);
    m.sources = std::move(s.sources);
    m.level = std::move(s.level);
    m.edit_write = static_cast<WritePhase>(s.edit_write);
    m.edit_answer = std::move(s.edit_answer);
    m.may_programme = s.may_programme;
    m.may_air = s.may_air;
    m.may_ack = s.may_ack;
    m.may_clear = s.may_clear;
    m.pin_mode = s.pin_mode;
    m.air_on = s.air_on;
    m.idle_s = s.idle_s;
    m.order = static_cast<WritePhase>(s.order);
    m.order_why = std::move(s.order_why);
    m.history = std::move(s.history);
    m.analyzer = std::move(s.analyzer);
    m.notices = std::move(s.notices);
    m.power = std::move(s.power);
    m.streams = std::move(s.streams);
    m.reception = std::move(s.reception);
    m.rds_profile = s.rds_profile;
    m.calibration = std::move(s.calibration);
    m.programs = std::move(s.programs);
    m.ews = std::move(s.ews);
    m.ews_write = static_cast<WritePhase>(s.ews_write);
    m.ews_why = std::move(s.ews_why);
    m.preflight = std::move(s.preflight);
    m.clock = std::move(s.clock);
    m.clock_minute = clock_minute(m.clock, now_ms());
    m.zones = std::move(s.zones);
    m.clock_write = static_cast<WritePhase>(s.clock_write);
    m.processor = std::move(s.processor);
    m.audio = std::move(s.audio);
    m.audio_offered = s.audio_offered;
    m.listen = g_audio.state();
    m.processor_write = static_cast<WritePhase>(s.processor_write);
    m.processor_code = std::move(s.processor_code);
    m.chain_network = std::move(s.chain_network);
    m.chain_write = static_cast<WritePhase>(s.chain_write);
    m.chain_answer = std::move(s.chain_answer);
    m.streams_write = static_cast<WritePhase>(s.streams_write);
    m.streams_code = std::move(s.streams_code);
    m.tune_write = static_cast<WritePhase>(s.tune_write);
    m.streams_field = std::move(s.streams_field);
    m.commissioned = m.server_set ? s.commissioned : usb.commissioned;
    m.modes = m.server_set && s.modes >= 0 ? s.modes : usb.modes;
    m.profile = m.server_set && s.equipment != nullptr ? std::move(s.equipment) : usb.equipment;
    m.write = static_cast<WritePhase>(s.write);
    m.write_why = std::move(s.write_why);
    m.user = std::move(s.user);
    m.account = s.account;
    m.can_sign_in = m.server_set && (m.settings.source == Source::Usb || is_https(m.settings.server_url));
    // with a server the lists come from it; without one, over the USB link
    if (m.server_set) {
        m.list = std::move(s.list);
        m.list_state = s.list_state;
    } else {
        const std::lock_guard<std::mutex> lock(g_lock);
        m.list = g_usb_list;
        m.list_state = g_usb_list_state;
        m.list_usb = true;
    }
    if (m.settings.source == Source::Usb) {
        m.linked = usb.linked;
        m.state = usb.state;
        m.mute = mute_of(usb.mute);
        m.can_mute = usb.linked;
    } else {
        m.linked = s.linked;
        m.state = s.state;
        m.mute = s.mute;
        m.can_mute = s.may_mute;
    }
    g_on_air = m.state == EquipmentState::Transmitting;
    {
        const std::lock_guard<std::mutex> lock(g_code_lock);
        m.code_set = g_code.is_set();
    }
    char address[20] = "";
    wave_wifi_address(address, sizeof address);
    m.wifi_address = address;
    m.phone = g_phones.view(now_ms(), m.wifi_address);
    m.phone.enabled = phone::enabled();
    board_ethernet_address(address, sizeof address);
    m.cable_text = address;
    const update::Status u = update::status();
    m.update = phase_of(u.phase);
    m.update_version = u.version;
    m.update_reason = u.reason;
    m.update_percent = u.percent;
    m.receive_code = u.code;
    m.version = esp_app_get_description()->version;
    m.board = kBoard;
    m.dropped_frames = dropped;
    m.uptime_s = now_ms() / 1000;
    m.free_kb = static_cast<unsigned>(esp_get_free_heap_size() / 1024);
    m.can_restart = now_ms() > kConfirmAfterMs;
    return m;
}

// The bar of the splash moves only when what came before is done.
void boot_step(bool screen, BootStep step) {
    if (screen && lvgl_port_lock(0)) {
        splash_step(step);
        lvgl_port_unlock();
    }
}

__attribute__((noinline)) Ui* build_screens() {
    Ui* ui = nullptr;
    if (lvgl_port_lock(0)) {
        ui = new Ui(model_of(PanelView(), 0), actions());
        ui->start();
        lvgl_port_unlock();
    }
    return ui;
}

// The display, the splash on it, the light and the touch. The pages are built at the end of the start.
bool start_screen() {
    lv_display_t* display = nullptr;
    esp_err_t error = board_display_start();
    if (error == ESP_OK) {
        error = board_lvgl_start(&display);
    }
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "no screen: %s", esp_err_to_name(error));
        return false;
    }
    if (lvgl_port_lock(0)) {
        splash_show(g_settings.language, esp_app_get_description()->version);
        lvgl_port_unlock();
    }
    vTaskDelay(pdMS_TO_TICKS(150));  // the first picture is drawn before the light goes on
    board_backlight(g_settings.brightness);
    int address = 0;
    if (board_i2c_start() != ESP_OK || board_touch_start(display, &address) != ESP_OK) {
        ESP_LOGW(TAG, "no touch: the screen only shows");
    }
    return true;
}

// The sound that arrives is played in its own task, which waits for the codec and never for the screen.
void loudspeaker(void*) {
    int quiet = 0;
    for (;;) {
        const std::string sound = g_audio.take();
        if (!sound.empty()) {
            audio_out_write(sound.data(), sound.size(), g_volume.load());
            quiet = 0;
            continue;
        }
        if (++quiet == 50) {  // half a second without sound: the amplifier goes off
            audio_out_close();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// The port has a task of its own, so that drawing never leaves the bytes of the computer waiting.
void usb_link(void* given) {
    PanelApp& app = *static_cast<PanelApp*>(given);
    for (;;) {
        {
            const std::lock_guard<std::mutex> lock(g_usb_lock);
            if (g_usb_mute.exchange(false)) {
                app.link().mute(now_ms());
            }
            g_usb_view = app.step(now_ms, 0);
            if (!g_usb_view.linked) {
                g_phones.lost();
                g_audio.lost();
            }
            if (const std::optional<ListenFrame> asked = g_audio.next()) {
                app.send(app.link().encoded(asked->type, asked->id, asked->payload));
            }
            // what the phones send goes out while the port takes it, a few frames a turn
            for (int i = 0; i < 8; ++i) {
                const std::optional<PhoneFrame> next = g_phones.next();
                if (!next || !app.send(app.link().encoded(next->type, next->connection, next->payload))) {
                    break;
                }
                g_phones.written();
            }
        }
        vTaskDelay(1);
    }
}

}  // namespace

extern "C" void app_main(void) {
    g_settings = store::load();
    g_code = CodeGate(store::load_code(), {CONFIG_SYNWAVE_CODE_TRIES, CONFIG_SYNWAVE_CODE_LOCK_MINUTES * 60000ULL}, now_ms());
    g_jobs = xQueueCreate(8, sizeof(std::function<void()>*));
    update::switches(g_settings.update_github, g_settings.update_package);

    const bool screen = start_screen();
    boot_step(screen, BootStep::Network);
    const esp_err_t cable = board_ethernet_start(nullptr);
    if (cable != ESP_OK) {
        ESP_LOGW(TAG, "no cable network: %s", esp_err_to_name(cable));
    }
    boot_step(screen, BootStep::Services);
    xTaskCreate(work, "jobs", 12288, nullptr, 4, nullptr);
    net::start(g_settings);
    later(join_saved);

    boot_step(screen, BootStep::Link);
    static UsbPort port;
    static PanelApp app(port);
    app.link().set_api(&net::usb_channel());
    app.link().on_other([](const Frame& frame, std::uint64_t now) {
        if (frame.type == MessageType::AudioData || frame.type == MessageType::AudioEnd) {
            g_audio.frame(frame);
        } else {
            g_phones.frame(frame, now);
        }
    });
    if (screen && audio_out_start(board_i2c_bus()) == ESP_OK) {
        xTaskCreate(loudspeaker, "sound", 4096, nullptr, 5, nullptr);
    } else {
        ESP_LOGW(TAG, "no loudspeaker: the screen only shows");
    }
    if (port.open()) {
        xTaskCreate(usb_link, "usb", 12288, &app, 6, nullptr);
    } else {
        ESP_LOGE(TAG, "cannot open the USB port: no data from the compute module (unknown)");
    }
    phone::start(g_phones);
    boot_step(screen, BootStep::Pages);
    Ui* const ui = screen ? build_screens() : nullptr;
    boot_step(screen, BootStep::Ready);
    ESP_LOGI(TAG, "SYNWAVE-HMI %s started", esp_app_get_description()->version);

    std::uint64_t drawn = 0;
    std::uint64_t touched = 0;
    PanelView view;
    bool confirmed = false;
    bool listed_by_server = false;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(kReadWaitMs));
        const std::uint64_t now = now_ms();
        // the list of the open page goes to whoever answers it: the server or, without one, the USB link
        {
            ListKind kind = ListKind::None;
            std::size_t offset = 0;
            bool asked = false;
            bool server = false;
            {
                const std::lock_guard<std::mutex> lock(g_lock);
                asked = g_list_asked;
                g_list_asked = false;
                kind = g_open_list;
                offset = g_open_offset;
                server = net::usable(g_settings);
            }
            // a list asked for before the computer offered the pages moves to whoever answers it now
            if (server != listed_by_server && kind != ListKind::None) {
                asked = true;
            }
            listed_by_server = server;
            if (asked) {
                net::open_list(server ? kind : ListKind::None, offset);
            }
            const std::lock_guard<std::mutex> usb_lock(g_usb_lock);
            if (asked) {
                app.link().open_list(server ? ListKind::None : kind, offset, now);
            }
            view = g_usb_view;
            const std::lock_guard<std::mutex> lock(g_lock);
            g_usb_list = app.link().list();
            g_usb_list_state = app.link().list_state();
        }
        if (ui != nullptr && now - drawn >= kDrawEveryMs && lvgl_port_lock(50)) {
            drawn = now;
            // nobody at the screen: whoever signed in is signed out and the summary is shown; otherwise the server is told
            // that the person is still there
            const net::Snapshot session = net::snapshot(now);
            if (!session.user.empty()) {
                const std::uint32_t idle = lv_display_get_inactive_time(nullptr);
                // the lock time of CONFIG over USB and that of the server: the shorter one applies
                std::uint32_t idle_s = session.idle_s;
                std::optional<PanelSettings> given;
                {
                    const std::lock_guard<std::mutex> lock(g_usb_lock);
                    given = app.link().settings();
                }
                if (given && given->session_idle_s != 0 && given->session_idle_s < idle_s) {
                    idle_s = given->session_idle_s;
                }
                if (idle > idle_s * 1000) {
                    net::sign_out();
                    ui->show(Page::Status);
                } else if (idle < kTouchEveryMs && now - touched >= kTouchEveryMs) {
                    touched = now;
                    net::touch();
                }
            }
            unsigned dropped = 0;
            {
                const std::lock_guard<std::mutex> lock(g_usb_lock);
                view = g_usb_view;
                dropped = app.link().dropped_frames();
            }
            ui->update(model_of(view, dropped));
            lvgl_port_unlock();
        }
        update::tick();
        // a new version is kept only after a minute with the screen up
        if (!confirmed && ui != nullptr && now > kConfirmAfterMs) {
            confirmed = true;
            update::confirm_running();
        }
    }
}
