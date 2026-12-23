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

    const char* const pages[] = {"status", "network", "server", "settings", "update", "about"};
    for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
        Model m = sample();
        m.settings.language = language;
        const std::string head = std::string(kLanguages[static_cast<std::size_t>(language)]) + "_";
        for (int page = 0; page < 6; ++page) {
            ui.show(static_cast<Page>(page));
            ui.update(m);
            save(out, head + pages[page]);
        }
        Model ready = m;
        ready.state = EquipmentState::Standby;
        ready.code_set = true;
        ui.show(Page::Update);
        ui.update(ready);
        ui.ask_code(false);
        save(out, head + "update-code");
        ui.show(Page::Status);
        ui.ask_code(true);
        save(out, head + "code-change");
        ui.show(Page::Status);
        ui.ask(true);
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
        for (const Page page : {Page::Status, Page::Settings}) {
            ui.show(page);
            ui.update(m);
            save(out, "theme" + std::to_string(i) + "_" + pages[static_cast<int>(page)]);
        }
    }
    std::printf("SCREENS=%s pictures=%d\n", g_failures == 0 ? "PASS" : "FAIL", g_pictures);
    return g_failures == 0 ? 0 : 1;
}
