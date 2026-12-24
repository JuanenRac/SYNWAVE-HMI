// =============================================================================
// SYNWAVE - tests/screens/main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Draws the real screens with made-up data and writes them as PPM pictures:
//   synwave_screens OUTPUT_DIR
// Every page in the eight languages with the main theme, and the status and settings pages in every theme.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "catalog_data.hpp"
#include "readings_view.hpp"
#include "screen_text.hpp"
#include "themes.hpp"
#include "ui.hpp"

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

namespace {

using namespace synwave::hmi;

constexpr int kWidth = 1024;
constexpr int kHeight = 600;
std::uint16_t g_buffer[kWidth * kHeight];
std::uint32_t g_tick = 0;
int g_failures = 0;
int g_pictures = 0;

std::uint32_t tick() { return g_tick; }

void flush(lv_display_t* display, const lv_area_t*, std::uint8_t*) { lv_display_flush_ready(display); }

void save(const std::string& directory, const std::string& name) {
    for (int i = 0; i < 20; ++i) {
        g_tick += 20;
        lv_timer_handler();
    }
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    const std::string path = directory + "/" + name + ".ppm";
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
        ++g_failures;
        return;
    }
    std::fprintf(file, "P6\n%d %d\n255\n", kWidth, kHeight);
    std::vector<std::uint8_t> row(kWidth * 3);
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const std::uint16_t p = g_buffer[y * kWidth + x];
            row[x * 3] = static_cast<std::uint8_t>(((p >> 11) & 0x1F) * 255 / 31);
            row[x * 3 + 1] = static_cast<std::uint8_t>(((p >> 5) & 0x3F) * 255 / 63);
            row[x * 3 + 2] = static_cast<std::uint8_t>((p & 0x1F) * 255 / 31);
        }
        std::fwrite(row.data(), 1, row.size(), file);
    }
    std::fclose(file);
    ++g_pictures;
}

Model sample() {
    Model m;
    m.settings.wifi_ssid = "Studio";
    m.settings.server_url = "https://synwave.local";
    m.settings.cert_sha256 = std::string(64, 'a');  // made up
    m.settings.update_github = true;
    m.settings.update_package = true;
    m.token_saved = true;
    m.linked = true;
    m.state = EquipmentState::Transmitting;
    m.can_mute = true;
    m.wifi_address = "192.168.0.50";
    m.networks = {{"Studio", -48, true}, {"Workshop", -67, true}, {"Guest", -80, false}};
    m.update = UpdatePhase::Available;
    m.update_version = "9.9.9";
    m.version = "0.0.0";
    m.board = "simulator";
    m.uptime_s = 3 * 3600 + 25 * 60;
    m.free_kb = 18432;
    m.can_restart = true;
    m.server_set = true;
    // made-up answers in the shape of the server, read by the same code as the real ones
    m.detail = parse_details(
        R"({"status":"ok","data":{"health":"ONLINE","simulated":true,"config_generation":7,"transmitter":{"state":"TX_ACTIVE",
"rf_condition":"ACTIVE","transmit":"inhibited","blockers":["REFERENCE_LOCKED"],
"mute_feedback":{"command_mute":false,"rf_permit":true,"rf_silent":null}}}})",
        R"({"status":"ok","data":{"readings":[{"metric_id":"pa.forward_power","instance":"1","value":248.5,"unit":"W","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"pa.reflected_power","instance":"1","value":3.1,"unit":"W","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"pa.vswr","instance":"1","value":1.25,"unit":"ratio","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"pa.module_temperature","instance":"1","value":41.5,"unit":"degC","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"supply.total_power","value":462,"unit":"W","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"frequency.carrier","instance":"1","value":100500000,"unit":"Hz","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"fans.speed","instance":"2","value":null,"unit":"rpm","quality":"SENSOR_FAULT","origin":"SIMULATED"},
{"metric_id":"psu.output_voltage","instance":"1","value":48,"unit":"V","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"psu.dc_ok","instance":"1","value":1,"unit":"bool","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"supply.rail_voltage","instance":"fpga","value":1,"unit":"V","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"thermal.fpga_temperature","value":55.2,"unit":"degC","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"frequency.reference_source","value":1,"unit":"enum","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"frequency.reference_locked","value":1,"unit":"bool","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"fm.audio_level_left","instance":"1","value":-12.3,"unit":"dBFS","quality":"VALID","origin":"SIMULATED"}]}})",
        R"({"status":"ok","data":{"alarms":[{"code":"SENSOR_FAULT","severity":"WARNING","source":"simulator",
"started_at":"2030-01-02T10:15:00Z","updated_at":"2030-01-02T10:15:00Z","active":true,"latched":false},
{"code":"RF_MUTE_UNCONFIRMED","severity":"CRITICAL","source":"server","started_at":"2030-01-01T08:00:00Z",
"updated_at":"2030-01-01T08:20:00Z","active":false,"latched":true,"acknowledged_by":"maria"}]}})",
        R"({"status":"ok","data":{"settings":{"input_sample_rate_hz":48000,"input_channels":2,"input_format":"s16",
"preemphasis_us":50,"fm_enabled":true,"dab_enabled":true,"ensemble.label":"SYNWAVE Lab","ensemble.id":"4FFF",
"service.4001.label":"Radio One","service.4002.label":"Radio Two","subchannel.1.bitrate_kbps":64,
"subchannel.5.bitrate_kbps":48,"rds_enabled":true,"rds_ps":"SYNWAVE","rds_radiotext":"Laboratory test signal",
"rds_pi":11265,"rds_pty":10,"rds_tp":false,"rds_ta":false,"rds_music":true,"rds_level":0.03}}})");
    m.detail.server_version = "0.0.0";
    return m;
}

// Every letter of every text must have its glyph in the fonts of its language, or the screen shows an empty box.
void check_glyphs() {
    const lv_font_t* const latin[] = {&synwave_font_latin_s, &synwave_font_latin_m, &synwave_font_latin_l};
    const lv_font_t* const japanese[] = {&synwave_font_ja_s, &synwave_font_ja_m, &synwave_font_ja_l};
    const lv_font_t* const chinese[] = {&synwave_font_zh_s, &synwave_font_zh_m, &synwave_font_zh_l};
    const auto need = [](const lv_font_t* font, const char* words, const char* where) {
        for (std::size_t at = 0; words[at] != '\0';) {
            // UTF-8: the first byte says how many follow.
            const auto first = static_cast<unsigned char>(words[at++]);
            const int more = first >= 0xF0 ? 3 : (first >= 0xE0 ? 2 : (first >= 0xC0 ? 1 : 0));
            std::uint32_t letter = more == 0 ? first : first & (0x3Fu >> more);
            for (int i = 0; i < more; ++i) {
                letter = (letter << 6) | (static_cast<unsigned char>(words[at++]) & 0x3Fu);
            }
            lv_font_glyph_dsc_t glyph;
            if (!lv_font_get_glyph_dsc(font, &glyph, letter, 0)) {
                std::fprintf(stderr, "no glyph U+%04X for %s\n", static_cast<unsigned>(letter), where);
                ++g_failures;
            }
        }
    };
    for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
        const std::string code = kLanguages[static_cast<std::size_t>(language)];
        const auto& fonts = code == "ja" ? japanese : (code == "zh" ? chinese : latin);
        for (const TextRow& row : kTexts) {
            for (const lv_font_t* font : fonts) {
                need(font, row.words[static_cast<std::size_t>(language)], row.key);
            }
        }
        for (const QuantityName& quantity : kQuantityNames) {
            for (const lv_font_t* font : fonts) {
                need(font, quantity.name[static_cast<std::size_t>(language)], "a quantity name");
            }
        }
        for (const QuantityName& group : kGroupNames) {
            for (const lv_font_t* font : fonts) {
                need(font, group.name[static_cast<std::size_t>(language)], "a group name");
            }
        }
        need(&synwave_font_names, kLanguageNames[static_cast<std::size_t>(language)], "a language name");
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: synwave_screens OUTPUT_DIR\n");
        return 64;
    }
    const std::string out = argv[1];
    lv_init();
    check_glyphs();
    lv_tick_set_cb(tick);
    lv_display_t* display = lv_display_create(kWidth, kHeight);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, g_buffer, nullptr, sizeof g_buffer, LV_DISPLAY_RENDER_MODE_DIRECT);

    Actions actions;
    actions.mute = [] {};
    actions.receive = [](bool) {};
    Ui ui(sample(), actions);
    ui.start();

    const char* const pages[] = {"status", "transmitter", "power", "audio", "dab", "rds", "alarms",
                                 "network", "system", "update", "settings"};
    constexpr int kPages = 11;
    for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
        Model m = sample();
        m.settings.language = language;
        const std::string head = std::string(kLanguages[static_cast<std::size_t>(language)]) + "_";
        for (int page = 0; page < kPages; ++page) {
            ui.show(static_cast<Page>(page));
            ui.update(m);
            save(out, head + pages[page]);
        }
        for (std::size_t part = 1; part < kPowerParts.size(); ++part) {
            ui.show_power(part);
            ui.update(m);
            save(out, head + "power-" + std::string(kPowerParts[part].title));
        }
        ui.show_power(0);
        ui.show_server(true);
        ui.update(m);
        save(out, head + "server");
        Model unpaired = m;
        unpaired.settings.cert_sha256.clear();
        unpaired.pairing = PairPhase::Failed;
        ui.update(unpaired);
        save(out, head + "server-unpaired");
        Model found = m;
        found.pairing = PairPhase::Found;
        found.pair_fingerprint = std::string(64, 'b');
        ui.update(found);
        save(out, head + "server-pairing");
        ui.show_server(false);
        Model bare = m;
        bare.server_set = false;
        bare.detail = Details();
        ui.show(Page::Transmitter);
        ui.update(bare);
        save(out, head + "no-server");
        Model ready = m;
        ready.state = EquipmentState::Standby;
        ready.code_set = true;
        ui.show(Page::System);
        ui.update(ready);
        save(out, head + "system-code-set");
        ui.ask_code(Question::Restart);
        save(out, head + "protected-code");
        ui.show(Page::System);
        ui.ask(Question::Reset);
        save(out, head + "reset-question");
        ui.show(Page::Update);
        ui.update(ready);
        ui.ask_code(Question::Install);
        save(out, head + "update-code");
        ui.show(Page::Status);
        ui.define_code();
        save(out, head + "code-change");
        ui.show(Page::Status);
        ui.ask(Question::Mute);
        save(out, head + "mute-question");
        ui.show(Page::Status);
        Model muted = m;
        muted.state = EquipmentState::RfMuted;
        muted.mute = NetMute::Confirmed;
        ui.update(muted);
        save(out, head + "status-muted");
        Model alone = m;
        alone.linked = false;
        alone.can_mute = false;
        alone.state = EquipmentState::Unknown;
        ui.update(alone);
        save(out, head + "status-unknown");
    }
    for (int i = 0; i < static_cast<int>(kThemes.size()); ++i) {
        Model m = sample();
        m.settings.theme = i;
        for (const Page page : {Page::Status, Page::Settings, Page::Alarms}) {
            ui.show(page);
            ui.update(m);
            save(out, "theme" + std::to_string(i) + "_" + pages[static_cast<int>(page)]);
        }
    }
    std::printf("SCREENS=%s pictures=%d\n", g_failures == 0 ? "PASS" : "FAIL", g_pictures);
    return g_failures == 0 ? 0 : 1;
}
