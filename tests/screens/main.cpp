// =============================================================================
// SYNWAVE - tests/screens/main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Draws the real screens with made-up data and writes them as PPM pictures:
//   synwave_screens OUTPUT_DIR
// Every page in the eight languages with the main theme, and the status and settings pages in every theme. A letter without
// glyph or a text that does not fit in its box fails.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "catalog_data.hpp"
#include "audio_sample.hpp"
#include "processor_sample.hpp"
#include "rf_sample.hpp"
#include "editing.hpp"
#include "logo/logo_images.hpp"
#include "readings_view.hpp"
#include "screen_text.hpp"
#include "splash.hpp"
#include "streams.hpp"
#include "themes.hpp"
#include "phone_text.hpp"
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

// A label that leaves the screen or the box that holds it, or that is cut with dots, is a text that does not fit in its
// language. What scrolls sideways is left alone.
void check_fit(lv_obj_t* object, const std::string& picture) {
    if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) {
        return;
    }
    if (lv_obj_check_type(object, &lv_label_class)) {
        lv_area_t own;
        lv_obj_get_coords(object, &own);
        lv_obj_t* parent = lv_obj_get_parent(object);
        lv_area_t held;
        lv_obj_get_coords(parent, &held);
        const bool scrolls = lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE) && (lv_obj_get_scroll_dir(parent) & LV_DIR_HOR) != 0 &&
                             (lv_obj_get_scroll_left(parent) > 0 || lv_obj_get_scroll_right(parent) > 0);
        const char* words = lv_label_get_text(object);
        bool cut = false;
        const lv_label_long_mode_t mode = lv_label_get_long_mode(object);
        if (mode == LV_LABEL_LONG_DOT || mode == LV_LABEL_LONG_CLIP) {
            lv_point_t natural;
            lv_text_get_size(&natural, words, lv_obj_get_style_text_font(object, LV_PART_MAIN),
                             lv_obj_get_style_text_letter_space(object, LV_PART_MAIN), 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            cut = natural.x > lv_obj_get_content_width(object) + 1;
        }
        const bool outside = !scrolls && (own.x1 < held.x1 - 1 || own.x2 > held.x2 + 1 || own.x2 >= kWidth);
        if (cut || outside) {
            std::fprintf(stderr, "text does not fit in %s: \"%s\" (%s)\n", picture.c_str(), words, cut ? "cut" : "outside");
            ++g_failures;
        }
    }
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        check_fit(lv_obj_get_child(object, static_cast<std::int32_t>(i)), picture);
    }
}

// The visible labels that say the data is simulated, in any language.
int simulated_notices(lv_obj_t* object) {
    // the words of a sign are hidden in a button that is shown: they count; anything else hidden does not
    const bool words = lv_obj_check_type(object, &lv_label_class);
    if (!words && lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) {
        return 0;
    }
    int found = 0;
    if (words) {
        for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
            if (std::strstr(lv_label_get_text(object), text(Text::simulated, language)) != nullptr) {
                found = 1;
            }
        }
    }
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        found += simulated_notices(lv_obj_get_child(object, static_cast<std::int32_t>(i)));
    }
    return found;
}

void save(const std::string& directory, const std::string& name) {
    for (int i = 0; i < 20; ++i) {
        g_tick += 20;
        lv_timer_handler();
    }
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    check_fit(lv_screen_active(), name);
    check_fit(lv_layer_top(), name);
    if (simulated_notices(lv_screen_active()) > 1) {
        std::fprintf(stderr, "simulated data is said more than once in %s\n", name.c_str());
        ++g_failures;
    }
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
    m.clock_minute = 12 * 60 + 30;
    m.settings.wifi_ssid = "Studio";
    m.settings.server_url = "https://synwave.local";
    m.settings.cert_sha256 = std::string(64, 'a');  // made up
    m.settings.update_github = true;
    m.settings.update_package = true;
    m.token_saved = true;
    m.linked = true;
    m.state = EquipmentState::Transmitting;
    m.can_mute = true;
    m.can_stop = true;
    m.can_renew = true;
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
"rf_condition":"ACTIVE","transmit":"inhibited","blockers":["REFERENCE_OK"],"canonical_state":"TX_ACTIVE",
"tx_request":{"kind":"activate","status":"CONFIRMED"},
"mute_feedback":{"command_mute":false,"rf_permit":true,"rf_silent":null},
"reference":{"source":"NONE","lost_at":"2030-01-02T10:00:00Z","remaining_s":{"fm":3540,"dab":1740}},
"local_only":{"locked":false,"readable":true}}}})",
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
{"metric_id":"supply.input_voltage","value":231,"unit":"V","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"supply.input_current","value":2.1,"unit":"A","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"pa.drain_voltage","instance":"1","value":47.95,"unit":"V","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"frequency.reference_error","value":-0.2,"unit":"ppb","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"fm.deviation_peak","instance":"1","value":68210,"unit":"Hz","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"fm.pilot_deviation","instance":"1","value":6750,"unit":"Hz","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"dab.capacity_used","instance":"1","value":168,"unit":"CU","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"dab.lost_frames","instance":"1","value":0,"unit":"count","quality":"VALID","origin":"SIMULATED"},
{"metric_id":"fm.audio_level_left","instance":"1","value":-12.3,"unit":"dBFS","quality":"VALID","origin":"SIMULATED"}]}})",
        R"({"status":"ok","data":{"alarms":[{"alarm_id":"a1","code":"SENSOR_FAULT","severity":"WARNING","source":"simulator",
"started_at":"2030-01-02T10:15:00Z","updated_at":"2030-01-02T10:15:00Z","active":true,"latched":false},
{"alarm_id":"a2","code":"RF_MUTE_UNCONFIRMED","severity":"CRITICAL","source":"server","started_at":"2030-01-01T08:00:00Z",
"updated_at":"2030-01-01T08:20:00Z","active":false,"latched":true,"acknowledged_by":"maria"}]}})",
        R"wave({"status":"ok","data":{"channels":[{"channel":1,"origin":"SIMULATED","quality":"VALID","frequency_hz":100500000,"on_air":true,"input":{"source":"simulated-tone","level_left_dbfs":-12.3,"level_right_dbfs":-12.8,"peak_left_dbfs":-6.3,"peak_right_dbfs":-6.8,"silence":false},"processing":{"preemphasis_us":50,"stereo":true,"limiter":false},"mpx":{"deviation_peak_hz":68210,"power_dbr":-1.5,"pilot_deviation_hz":6750,"pilot_frequency_hz":19000,"rds_deviation_hz":2000},"rds":{"ct":"2030-01-02T10:15:00Z","enabled":true,"pi":"2C01","ps":"SYNWAVE","rt":"Laboratory test signal","pty":10,"tp":false,"ta":false,"ms":true,"af_hz":[100500000],"groups_per_second":11.4,"block_error_rate":null}}]}})wave",
        R"wave({"status":"ok","data":{"channels":[{"channel":1,"origin":"SIMULATED","quality":"VALID","block":"5A","frequency_hz":174928000,"on_air":true,"ensemble":{"eid":"4FFF","ecc":"E1","label":"Simulated","short_label":"Sim","mode":1},"capacity":{"total_cu":864,"used_cu":168},"subchannels":[{"id":0,"start_cu":0,"size_cu":96,"bitrate_kbps":128,"protection":{"profile":"EEP_A","level":3}}],"services":[{"sid":"4FF1","label":"Simulated 1","short_label":"Sim 1","programme_type":10,"language":9,"kind":"AUDIO","codec":"DAB_PLUS","subchannel_ids":[0],"audio":{"level_left_dbfs":-14.1,"level_right_dbfs":-13.7,"silence":false},"dls":"Simulated service 1","slideshow":false}],"fic":{"fibs":3000,"crc_errors":0},"msc":{"frames":1000,"rs_corrected":0,"rs_uncorrected":0,"au_crc_errors":0},"eti":{"active":true,"frames":1000,"frame_bytes":6144,"fct":0,"fp":0,"crc_errors":0,"lost_frames":0},"edi":{"active":false},"tist":{"present":false},"errors":{"input_underruns":0,"input_losses":0,"late_frames":0}}]}})wave");
    for (int i = 0; i <= 120 && !m.detail.fm.empty(); ++i) {
        const int hz = i * 500;
        const float level = hz > 0 && hz <= 15000 ? -12.0f - static_cast<float>(hz) / 1000.0f
                            : (hz == 19000 ? -20.0f : (hz >= 23000 && hz <= 53000 ? -32.0f : -70.0f));
        m.detail.fm[0].spectrum.push_back(level);
    }
    if (!m.detail.fm.empty()) {
        m.detail.fm[0].step_hz = 500;
    }
    m.detail.server_version = "0.0.0";
    m.detail.equipment = parse_settings(
        R"json({"status":"ok","data":{"generation":7,"rf_off":false,"can_rollback":true,
"history_space":{"bytes_per_day":3100000,"used_bytes":21700000,"days_max":412},"values":{"fm.1.enabled":true,
"fm.1.frequency_hz":100500000,"fm.1.rds_ps":"SYNWAVE","dab.1.block":"5A"}}})json");
    m.may_configure = true;
    m.may_change = true;
    m.may_programme = true;
    m.can_sign_in = true;
    return m;
}

// Made-up rows in the shape of the server, read by the same code as the real ones.
ListPage sample_list(ListKind kind) {
    const char* body = kind == ListKind::Stations
        ? R"({"status":"ok","data":{"programs":[{"id":"fm1","name":"Station One","kind":"fm","selected":"auto","source":"primary"},
{"id":"dab1","name":"Ensemble One","kind":"dab","selected":"backup","source":"backup"}]}})"
        : (kind == ListKind::Inputs
               ? R"({"status":"ok","data":{"streams":[{"id":"main","name":"Main","kind":"rtp","address":"239.10.0.1","state":"ok"},
{"id":"spare","name":"Spare","kind":"aes67","address":"239.10.0.2","state":"lost"}]}})"
               : R"({"status":"ok","data":{"alarms":[{"alarm_id":"1","code":"SENSOR_FAULT","severity":"WARNING","updated_at":"2030-01-02T10:15:00Z","active":true}]}})");
    return *page_from_server(kind, body, 0, kScreenRows);
}

// Made-up streaming stations in the shape of the server, one in each state.
StreamsView sample_streams() {
    return parse_streams(R"json({"status":"ok","data":{"enabled":true,"report":{"on_air_rf":false,"channel":"5A","encoder":"odr","ensemble":{"id":"4FFF","label":"Simulated","short_label":"Simul","ecc":"E2"},
"capacity":{"used":288,"total":864},"output":true,"setup":{"name":"Sunday","modified":true},"setups":[{"name":"Sunday","stations":4,"used_cu":288},{"name":"Laboratory","stations":10,"used_cu":720}],"chain":{"state":"running","frames":1000},"alarms":[],
"encoders":{"synwave":true,"odr":true},"leveller":"synwave","levellers":{"synwave":true,"loudnorm":false},"external_inputs":["zmq","tcp","udp"],"network":{"zmq_enabled":false,"watch_multiplex":true,"inputs":[],"destinations":[{"id":1,"kind":"udp","address":"239.100.100.100","port":65000,"pft":true,"fec":5,"enabled":true},{"id":2,"kind":"tcp","address":"192.168.100.100","port":65001,"pft":false,"fec":null,"enabled":false}]},
"channel_modes":{"dab+":["stereo","mono","parametric_stereo"],"dab":["stereo","joint_stereo","dual_mono","mono"]},"outputs":{"eti_file":"","eti_tcp_listen":"0.0.0.0:9200","edi_file":"","edi_tcp_listen":"","edi_udp":"239.0.0.1:12000"},"stations":[
{"id":0,"name":"Station One","on_air":"main","encoder_in_use":"synwave","leveller_in_use":"synwave","label":"Station One","short_label":"Station","sid":"E501","url":"http://radio.example/one","bitrate_kbps":96,"codec":"dab+","channel_mode":"mono","mux_input":"ok","protection":3,"language":10,"genre":10,"title":"Simulated artist - Simulated song","enabled":true,"capacity_units":72,"levels":{"peak_l":-7.5,"peak_r":-8.1,"rms_l":-18.2,"rms_r":-19.0,"hold_l":-5.0,"hold_r":-6.5,"clip_l":false,"clip_r":false},"alarms":[]},
{"id":1,"name":"Station Two","on_air":"backup","title":"","enabled":true,"capacity_units":72,"levels":{"peak_l":-0.4,"peak_r":-3.0,"rms_l":-9.0,"rms_r":-12.0,"hold_l":0.0,"hold_r":-2.0,"clip_l":true,"clip_r":false},"alarms":[{"code":"BACKUP","severity":"warning"},{"code":"MUX_INPUT","severity":"warning"}]},
{"id":2,"name":"Station Three","on_air":"silence","title":"","enabled":true,"capacity_units":72,"levels":{"peak_l":null,"peak_r":null,"rms_l":null,"rms_r":null},"alarms":[{"code":"SILENCE","severity":"critical"},{"code":"DEAD_AIR","severity":"warning"},{"code":"ENCODER","severity":"critical"}]},
{"id":3,"name":"Station Four","on_air":"off","title":"","enabled":false,"levels":null,"alarms":[]},
{"id":4,"name":"Station Five","on_air":"external","external_encoder":"zmq:127.0.0.1:9201","codec":"dab+","bitrate_kbps":96,"title":"","enabled":true,"levels":null,"alarms":[{"code":"ZMQ_OFF","severity":"critical"},{"code":"PORT_TAKEN","severity":"critical"}]}]}}})json");
}

// A made-up waterfall: a signal in the middle that comes and goes over noise.
Waterfall sample_waterfall() {
    std::string body = R"({"status":"ok","data":{"reading":{"rows":[)";
    for (int row = 0; row < 40; ++row) {
        body += std::string(row == 0 ? "" : ",") + R"({"sequence":)" + std::to_string(row + 1) + R"(,"levels":[)";
        for (int bin = 0; bin < 512; ++bin) {
            const int away = bin > 256 ? bin - 256 : 256 - bin;
            const int level = away < 60 + row ? -25 - away / 4 - (row % 7) * 3 : (bin % 97 == 0 ? -55 : -95 - (bin * 7 + row * 13) % 11);
            body += std::string(bin == 0 ? "" : ",") + std::to_string(level);
        }
        body += R"(],"center_hz":100500000,"simulated":true})";
    }
    return parse_waterfall(body + "]}}}");
}

// The audio processor page, FM and DAB+, with SIMULATED answers (processor_sample.hpp).
void draw_processor(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    Model m = base;
    m.may_programme = true;
    m.pin_mode = false;
    m.user.clear();
    m.code_set = true;
    m.processor = parse_processor(processor_sample::view());
    m.processor.frame = parse_processor_frame(processor_sample::meters_fm());
    if (!m.processor.loaded || !m.processor.frame.loaded) {
        std::fprintf(stderr, "the sample of the audio processor does not parse\n");
        ++g_failures;
    }
    const auto end = [&](const std::string& name, int at) {
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), at, LV_ANIM_OFF);
        save(out, name);
    };
    // the page keeps the processor last chosen: with only FM in the answer it starts there
    Model fm = m;
    fm.processor.units.erase(std::remove_if(fm.processor.units.begin(), fm.processor.units.end(),
                                            [](const ProcessorUnit& unit) { return !unit.fm; }),
                             fm.processor.units.end());
    ui.show(Page::Processor);
    ui.update(fm);
    ui.update(m);
    save(out, head + "processor");
    end(head + "processor-middle", 440);
    end(head + "processor-end", 10000);
    ui.ask(Question::Processor);
    save(out, head + "processor-question");
    Model dab = m;
    std::vector<ProcessorUnit> only;
    for (const ProcessorUnit& unit : m.processor.units) {
        if (!unit.fm) {
            only.push_back(unit);
        }
    }
    dab.processor.units = only;
    dab.processor.frame = parse_processor_frame(processor_sample::meters_dab());
    ui.show(Page::Signal);
    ui.show(Page::Processor);
    ui.update(dab);
    save(out, head + "processor-dab");
    ui.show(Page::Status);
}

// The listen and meters page, with SIMULATED answers (audio_sample.hpp).
void draw_audio(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    Model m = base;
    m.audio = parse_audio(audio_sample::view());
    apply_audio_meters(audio_sample::meters(), m.audio);
    m.audio_offered = true;
    if (!m.audio.loaded || m.audio.levels.empty()) {
        std::fprintf(stderr, "the sample of the audio points does not parse\n");
        ++g_failures;
    }
    ui.show(Page::Audio);
    ui.update(m);
    save(out, head + "audio");
    m.listen.source = "station:1";
    m.listen.point = "stream";
    m.listen.sounding = true;
    ui.update(m);
    lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
    save(out, head + "audio-listening");
    ui.show(Page::Status);
}

// Every part of the analyzer tab of FM and DAB, with SIMULATED answers (rf_sample.hpp).
void draw_analyzer(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    static const char* const kDabParts[] = {"overview", "mask", "constellation", "impulse", "transmitters", "limits"};
    static const char* const kFmParts[] = {"overview", "mask", "limits"};
    Model m = base;
    m.may_configure = true;
    m.may_change = true;
    m.pin_mode = false;
    m.user.clear();
    m.code_set = true;
    const auto end = [&](const std::string& name) {
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, name);
    };
    for (const bool dab : {true, false}) {
        m.analyzer = parse_analyzer(rf_sample::kRfSummary, "", dab ? rf_sample::dab_figures() : rf_sample::fm_figures(), dab, rf_sample::kRfAlarms);
        const std::string name = head + "analyzer-" + (dab ? "dab-" : "fm-");
        if (dab) {
            ui.show_dab(3);
        } else {
            ui.show_fm(3);
        }
        for (std::size_t part = 1; part < (dab ? 6u : 3u); ++part) {
            ui.show_rf(part);
            ui.update(m);
            const std::string picture = name + (dab ? kDabParts[part] : kFmParts[part]);
            save(out, picture);
            end(picture + "-end");
        }
        ui.ask(Question::Analyzer);
        save(out, name + "question");
    }
    Model off = m;
    off.settings.analyzer_screens = false;
    ui.show_rf(0);
    ui.show_dab(3);
    ui.update(off);
    save(out, head + "analyzer-switched-off");
    ui.show_dab(0);
    ui.show_fm(0);
}

// Made-up answers in the shape of the server for what the screen changes.
void sample_editing(Model& m) {
    m.rds = std::make_shared<const edit::RdsDoc>(edit::parse_rds(
        R"json({"status":"ok","data":{"revision":4,"effective":{"ps":"SYNWAVE","radiotext":"Laboratory test signal"},"active":{"preset":"Night","reason":"week"},
"encoder_connected":false,"unsupported":["ps_modes","rt_messages"],"settings":{"enabled":true,"rds2":{"on":true,"levels_khz":[2.5,2,0]},"pi":"2C01","ps":"SYNWAVE","radiotext":"Laboratory test signal","pty":10,
"tp":false,"music":true,"clock_time":false,"af":[100.5],"follow_programme":true,"other_stations":[],"ps_mode":"frames","ps_align":"left","ps_text":"SYNWAVE laboratory","ps_step":1,"ps_seconds":2,
"ps_frames":[{"text":"SYNWAVE","seconds":3,"repeats":1,"enabled":true},{"text":"{time}","seconds":2,"repeats":1,"enabled":false}],
"switches":{"ps_modes":true,"rt_messages":true,"schedule":false,"timetable":true,"sources":true},"rt_clear":true,
"rt_messages":[{"text":"Laboratory test signal","by":"time","seconds":30,"enabled":true},{"text":"Call us on 000 000 000","by":"count","count":3,"seconds":30,"enabled":false}],
"timetable":{"week":[{"enabled":true,"preset":"Night","from":"22:00","to":"06:00","priority":0,"days":[1,2,3,4,5,6,7]}],"dates":[{"enabled":true,"preset":"Night","from":"00:00","to":"23:59","priority":1,"date":"2030-12-25"}],
"default_preset":"","override_preset":"Night","override_until":"2030-01-02T18:00","change_pi":false},"schedule":[],
"presets":[{"name":"Night","settings":{}},{"name":"Weekend","settings":{}}]}}})json"));
    m.sources = std::make_shared<const edit::SourcesDoc>(edit::parse_sources(
        R"({"status":"ok","data":{"revision":2,"sources":[{"id":"playout","name":"Playout","type":"http","enabled":true,"url":"https://playout.example/now","status":"ok","has_password":false,"shown":{"ps":"SONG","radiotext":"Simulated artist - Simulated song"}},
{"id":"broker","name":"Studio broker","type":"mqtt","enabled":false,"url":"mqtts://broker.example","username":"","has_password":false,"status":"off","error":""}]}})"));
    m.level = std::make_shared<const edit::LevelDoc>(edit::parse_level(
        R"({"status":"ok","data":{"revision":3,"level_db":-6,"configured_level_db":-3,"max_level_db":-1,"reason":"week","on_air":false,"simulated":true,
"clock":{"local":"2030-01-02 10:15","time_zone":"UTC","synchronised":true},"timetable":{"enabled":true,"default_level_db":null,"override_level_db":-9,"override_until":"2030-01-02T18:00","ramp_seconds":30,
"week":[{"enabled":true,"level_db":-6,"from":"22:00","to":"06:00","priority":0,"days":[6,7]}],"dates":[{"enabled":false,"level_db":-12,"from":"00:00","to":"23:59","priority":0,"date":"2030-12-25"}]}}})"));
}

// Every page of what the screen changes, its windows and why nothing can be changed.
// Scrolls the body of the open window to its end, where the rows added at the bottom are.
void dialog_end() {
    lv_obj_update_layout(lv_screen_active());
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(lv_screen_active()); ++i) {
        lv_obj_t* window = lv_obj_get_child(lv_screen_active(), static_cast<std::int32_t>(i));
        if (lv_obj_get_height(window) == kHeight - 56) {
            lv_obj_t* body = lv_obj_get_child(window, -1);
            lv_obj_scroll_to_y(body, lv_obj_get_scroll_y(body) + lv_obj_get_scroll_bottom(body), LV_ANIM_OFF);
        }
    }
}

void draw_chain_network(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    Model m = base;
    m.chain_network = parse_chain_network(
        R"({"status":"ok","data":{"enabled":true,"can_apply":true,"takes_network":true,"state":"rolled_back","detail":"the multiplexer did not start"}})",
        R"({"status":"ok","data":{"chain":{"link":"ok","network":{"zmq_enabled":true,"watch_multiplex":false,"inputs":[{"subchannel":1,"address":"127.0.0.1","port":9201}],"destinations":[{"id":1,"kind":"udp","address":"239.100.100.100","port":65000,"pft":true,"fec":5,"enabled":true}]}}}})");
    const auto outputs_end = [&](const std::string& name) {
        ui.show_dab(2);
        ui.update(m);
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, head + name);
    };
    outputs_end("dab-network");
    ui.network_open(true);
    save(out, head + "dab-network-window");
    ui.input_window(0);
    save(out, head + "dab-network-input");
    ui.show_dab(0);
    m.chain_write = WritePhase::Refused;
    m.chain_answer = edit::parse_answer(R"({"status":"error","error":{"code":"PERMISSION_DENIED"}})");
    m.pin_mode = true;
    m.may_change = false;
    outputs_end("dab-network-pin");
    ui.show_dab(0);
}

void draw_editing(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    Model m = base;
    sample_editing(m);
    m.code_set = true;
    m.edit_write = WritePhase::Done;
    const auto scrolled = [](int y) { lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), y, LV_ANIM_OFF); };
    const char* const tabs[] = {"data", "name", "messages", "schedule", "sources"};
    for (std::size_t tab = 0; tab < 5; ++tab) {
        ui.show_rds(tab);
        ui.update(m);
        save(out, head + "rds-" + tabs[tab]);
        scrolled(330);
        save(out, head + "rds-" + tabs[tab] + "-more");
        scrolled(10000);
        save(out, head + "rds-" + tabs[tab] + "-end");
    }
    Model two = m;
    two.rds_profile = 4;
    ui.update(two);
    ui.show_rds(5);
    ui.update(two);
    save(out, head + "rds-rds2");
    ui.update(m);
    ui.show_rds(3);
    ui.update(m);
    ui.ask(Question::Edit);
    save(out, head + "rds-question");
    Model refused = m;
    refused.edit_write = WritePhase::Refused;
    refused.edit_answer = edit::parse_answer(R"({"status":"error","error":{"code":"PERMISSION_DENIED"}})");
    ui.show_rds(0);
    ui.update(refused);
    save(out, head + "rds-refused");
    Model pin = m;
    pin.pin_mode = true;
    pin.user = "maria";
    pin.may_change = false;
    ui.update(pin);
    save(out, head + "rds-pin");
    ui.show(Page::Level);
    m.edit_write = WritePhase::Idle;
    ui.update(m);
    save(out, head + "level");
    scrolled(330);
    save(out, head + "level-more");
    scrolled(10000);
    save(out, head + "level-end");
    Model high = m;
    high.write = WritePhase::Refused;
    high.write_why = "INVALID_STATE: above_licensed_limit";
    high.edit_write = WritePhase::Refused;
    high.edit_answer = edit::parse_answer(
        R"({"status":"error","error":{"code":"INVALID_SCHEMA","details":{"problems":[{"field":"override_level_db","problem":"must not be above the licensed limit of -1 dB"}]}}})");
    scrolled(0);
    ui.update(high);
    save(out, head + "level-refused");
    Model off = m;
    off.settings.edit_rds = off.settings.edit_level = off.settings.edit_timetable = off.settings.edit_equipment = false;
    ui.update(off);
    save(out, head + "level-switched-off");
    ui.show(Page::Settings);
    ui.update(off);
    scrolled(250);
    save(out, head + "settings-editing");
    Model all = m;
    all.detail.outputs = parse_outputs(
        R"({"status":"ok","data":{"origin":"SIMULATED","fm":[{"channel":1,"enabled":true,"frequency_hz":100500000,"name":"SYNWAVE","deviation_peak_hz":68210},{"channel":2,"enabled":false,"frequency_hz":87500000}],"dab":[{"channel":1,"enabled":true,"block":"5A","frequency_hz":174928000,"label":"SYNWAVE","services":12,"used_cu":840,"chain":{"link":"OK","state":"running"}},{"channel":2,"enabled":false,"block":"5B"}]}})");
    all.detail.equipment.rf_off = true;
    ui.show(Page::Outputs);
    ui.update(all);
    save(out, head + "outputs");
}

// Made-up answers for the reception, the calibration, the programs of the server, and every cause of having no data.
void draw_extras(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    Model m = base;
    m.may_configure = true;
    m.pin_mode = false;
    m.reception = parse_reception(
        R"({"status":"ok","data":{"enabled":true,"link":"ok","reading":{"status":"receiving","control":true,"frames":1000,"ensemble":{"eid":20479,"label":"Simulated"},
"switches":{"multicast":false,"announce":true,"read_labels":true,"format":"coded"},"services":[{"sid":"4FF1","label":"Simulated 1","codec":"DAB+","bitrate_kbps":128,"selected":true,"sending":true},
{"sid":"4FF2","label":"Simulated 2","codec":"DAB+","bitrate_kbps":96,"selected":false,"sending":false}]}}})");
    m.calibration = parse_calibration(
        R"({"status":"ok","data":{"calibration_profiles":{"enabled":true,"profile":"Simulated bench","profiles":{"Simulated bench":{},"Simulated site":{}}}}})");
    m.programs = parse_programs(
        R"({"status":"ok","data":{"services":[{"unit":"synwave-server","state":"running","memory_bytes":73400320,"cpu_percent":2.5},
{"unit":"synwave-encoder","state":"not_running"},{"unit":"synwave-mux","state":"unknown"}]}})");
    ui.show_dab(2);
    ui.update(m);
    lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
    save(out, head + "reception");
    ui.show_dab(3);
    ui.show_rf(0);
    ui.update(m);
    lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
    save(out, head + "calibration");
    ui.show_dab(0);
    Model warning = m;
    warning.settings.ews_screen = true;
    warning.user = "maria";
    warning.ews = parse_ews(R"({"status":"ok","data":{"enabled":true,"active":false,"simulated":true}})");
    ui.show(Page::Alarms);
    ui.update(warning);
    save(out, head + "ews");
    ui.ask(Question::EwsStart);
    save(out, head + "ews-question");
    warning.preflight = parse_preflight(
        R"({"status":"ok","data":{"ready":false,"simulated":true,"checks":[{"id":"NO_LATCHED_FAULT","result":"PASS"},{"id":"TX_REQUEST","result":"NOT_EVALUATED"},{"id":"TELEMETRY_FRESH","result":"PASS"},{"id":"NO_OTHER_ALARM","result":"WARNING"},{"id":"LOCAL_LOCK_OPEN","result":"BLOCK"},{"id":"SCHEDULED_BACKUP","result":"NOT_APPLICABLE"}]}})");
    ui.show(Page::Transmitter);
    ui.update(warning);
    lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
    save(out, head + "preflight");
    ui.show(Page::System);
    ui.update(m);
    lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
    save(out, head + "programs");
    Model basic = m;
    sample_editing(basic);
    basic.rds_profile = 0;
    ui.show_rds(0);
    ui.update(basic);
    save(out, head + "rds-basic");
    for (int why = 1; why < kLinkWhys; ++why) {
        Model cut = base;
        cut.linked = false;
        cut.detail = Details();
        cut.state = EquipmentState::Unknown;
        cut.why = static_cast<LinkWhy>(why);
        cut.why_detail = "192.168.0.1";
        ui.show(Page::Status);
        ui.update(cut);
        save(out, head + "why-" + std::to_string(why));
        ui.show(Page::Network);
        ui.update(cut);
        save(out, head + "why-" + std::to_string(why) + "-network");
    }
    ui.show(Page::Status);
}

// The page of the paired phones: the switch off, a pairing window with its QR and a phone to remove.
void draw_phones(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    Model m = base;
    m.wifi_address = "192.168.1.60";  // made up
    m.phone.offered = true;
    ui.show(Page::Settings);
    ui.update(m);
    ui.phone_window();
    save(out, head + "phones-off");
    m.phone.enabled = true;
    m.phone.open = true;
    m.phone.left_s = 118;
    m.phone.url = "synwave://phone?v=1&h=192.168.1.60&p=7443&w=0a1b2c3d&s=ycnKy8zNzs_Q0dLT1NXW1w";  // made up
    m.phone.phones = {{"0123456789abcdef", "Pixel 9", true}, {"fedcba9876543210", "Tablet", false}};
    ui.update(m);
    save(out, head + "phones-pairing");
    ui.close_phones();
}

// The clock: the time in the corner, its window and the sign of a time that cannot be trusted.
void draw_clock(Ui& ui, const Model& base, const std::string& out, const std::string& head) {
    Model m = base;
    m.clock.valid = true;
    m.clock.synced = true;
    m.clock.zone = m.clock.zone_chosen = "Europe/Madrid";
    m.clock.machine_zone = "Europe/London";
    m.clock.ntp_server = "pool.ntp.org";
    m.clock_minute = 12 * 60 + 30;
    m.zones = std::make_shared<const std::vector<std::string>>(std::vector<std::string>{"UTC", "Europe/Madrid", "Europe/Paris", "America/Lima"});
    ui.show(Page::Settings);
    ui.update(m);
    ui.clock_window();
    save(out, head + "clock");
    ui.close_phones();
    m.clock.synced = false;
    m.clock_minute = -1;
    ui.update(m);
    ui.clock_window();
    save(out, head + "clock-unsynced");
    ui.close_phones();
    m.clock.internet = false;  // the time of a computer that has not synchronised it
    m.clock_minute = 12 * 60 + 30;
    ui.update(m);
    save(out, head + "clock-computer");
    ui.clock_window();
    save(out, head + "clock-computer-window");
    ui.close_phones();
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
        for (const PhoneRow& row : kPhoneTexts) {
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
        for (const auto* names : {kSettingNames.data(), kSettingGroups.data()}) {
            const std::size_t count = names == kSettingNames.data() ? kSettingNames.size() : kSettingGroups.size();
            for (std::size_t i = 0; i < count; ++i) {
                for (const lv_font_t* font : fonts) {
                    need(font, names[i].name[static_cast<std::size_t>(language)], "a setting name");
                }
            }
        }
        need(&synwave_font_names, kLanguageNames[static_cast<std::size_t>(language)], "a language name");
    }
}

void collect_buttons(lv_obj_t* object, std::vector<lv_obj_t*>& into) {
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        lv_obj_t* child = lv_obj_get_child(object, static_cast<std::int32_t>(i));
        if (lv_obj_check_type(child, &lv_button_class)) {
            into.push_back(child);
        }
        collect_buttons(child, into);
    }
}

// A made-up profile of the factory for FM, DAB or both.
std::shared_ptr<const FactoryProfile> made_for(int purpose) {
    auto made = std::make_shared<FactoryProfile>();
    made->purpose = purpose == kModeFm ? "FM" : (purpose == kModeDab ? "DAB" : "FM_DAB");
    made->features.fm = made->features.rds = (purpose & kModeFm) != 0;
    made->features.dab = made->features.dab_multiplex = made->features.dab_streaming = made->features.eti_edi = (purpose & kModeDab) != 0;
    return made;
}

// Presses the real buttons: from the five on the left, every page the mode offers can be opened.
void check_menu(Ui& ui, const Model& base, int purpose, int modes, bool all) {
    Model m = base;
    m.profile = made_for(purpose);
    m.modes = modes;
    m.settings.menu_all = all;
    ui.show(Page::Status);
    ui.update(m);
    for (std::size_t at = 0; at < sizeof kRail / sizeof kRail[0]; ++at) {
        lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(lv_screen_active(), 1), static_cast<std::int32_t>(at)), LV_EVENT_CLICKED,
                          nullptr);
        const Page group = kRail[at];
        if (ui.page() != group) {
            std::fprintf(stderr, "the button %zu on the left does not open its page\n", at);
            ++g_failures;
        }
        bool reached[kPages] = {};
        std::vector<lv_obj_t*> buttons;
        collect_buttons(lv_obj_get_child(lv_screen_active(), 2), buttons);
        const std::size_t count = buttons.size();
        for (std::size_t i = 0; i < count; ++i) {
            ui.show(group);
            buttons.clear();
            collect_buttons(lv_obj_get_child(lv_screen_active(), 2), buttons);
            if (i < buttons.size() && !lv_obj_has_state(buttons[i], LV_STATE_DISABLED)) {
                lv_obj_send_event(buttons[i], LV_EVENT_CLICKED, nullptr);
                reached[static_cast<std::size_t>(ui.page())] = true;
            }
        }
        ui.show(group);
        if (group != Page::Signal && group != Page::Rf && group != Page::Maintenance) {
            continue;
        }
        for (const MenuEntry& entry : kMenuEntries) {
            const bool offered = page_offer(entry.page, m.profile.get(), modes, all) == Offer::Shown;
            const bool there = reached[static_cast<std::size_t>(entry.page)];
            if (entry.parent == group && offered != there) {
                std::fprintf(stderr, "page %d with purpose %d, mode %d, all %d: %s\n", static_cast<int>(entry.page), purpose, modes,
                             static_cast<int>(all), offered ? "cannot be reached" : "is offered and should not be");
                ++g_failures;
            }
        }
    }
    ui.show(Page::Status);
}

// On every page: one notice with simulated data, none with data of hardware.
void check_notice(Ui& ui, const Model& base) {
    Model real = base;
    real.processor.simulated = false;
    real.audio = AudioView();
    real.detail.simulated = false;
    for (Reading& reading : real.detail.readings) {
        reading.hardware = true;
    }
    for (FmChannel& channel : real.detail.fm) {
        channel.hardware = true;
    }
    for (DabChannel& channel : real.detail.dab) {
        channel.hardware = true;
    }
    for (std::size_t page = 0; page < kPages; ++page) {
        for (const bool simulated : {true, false}) {
            ui.show(static_cast<Page>(page));
            ui.update(simulated ? base : real);
            const int found = simulated_notices(lv_screen_active());
            if (found != (simulated ? 1 : 0)) {
                std::fprintf(stderr, "page %zu, %s data: %d notices\n", page, simulated ? "simulated" : "real", found);
                ++g_failures;
            }
        }
    }
    ui.show(Page::Status);
}

// The splash (the animated logo), the groups of the menu, the signal path, About and what the mode and the factory leave out.
void draw_front(Ui& ui, const Model& base, const std::string& out, const std::string& head, bool modes_too) {
    const int language = base.settings.language;
    splash_show(language, "0.0.0");
    save(out, head + "splash-start");
    splash_step(BootStep::Services);
    save(out, head + "splash-half");
    if (language == 0) {
        // the animated logo at later moments
        for (int frame = 1; frame <= 3; ++frame) {
            g_tick += 300;
            save(out, head + "splash-frame" + std::to_string(frame));
        }
    }
    splash_step(BootStep::Ready);
    save(out, head + "splash-ready");
    for (int id = 0; id < logo::kAssets; ++id) {
        if (logo::image(static_cast<logo::Id>(id)) == nullptr) {
            std::fprintf(stderr, "layer %d of the logo does not unpack\n", id);
            ++g_failures;
        }
    }
    splash_close();

    const std::pair<Page, const char*> groups[] = {
        {Page::Signal, "signal"}, {Page::Rf, "rf"}, {Page::Maintenance, "maintenance"}, {Page::About, "about"}};
    for (const auto& group : groups) {
        ui.show(group.first);
        ui.update(base);
        save(out, head + group.second);
    }
    ui.show_status(true);
    ui.update(base);
    save(out, head + "status-all");
    ui.show_status(false);
    if (!modes_too) {
        return;
    }
    const std::string lang = kLanguages[static_cast<std::size_t>(language)];
    const std::pair<int, const char*> modes[] = {{kModeFm, "fm"}, {kModeDab, "dab"}, {kModeFm | kModeDab, "fm-dab"}};
    for (const auto& mode : modes) {
        Model m = base;
        m.modes = mode.first;
        const std::string name = "menu-" + lang + "-" + mode.second;
        ui.show(Page::Status);
        ui.update(m);
        save(out, name + "-status");
        ui.show(Page::Signal);
        ui.update(m);
        save(out, name + "-signal");
        m.settings.menu_all = true;
        ui.update(m);
        save(out, name + "-signal-all");
    }
    Model made = base;
    auto profile = std::make_shared<FactoryProfile>(*made_for(kModeFm));
    profile->source = "factory";
    profile->dac_module = "ECO";
    profile->power_model.id = "LAB-300";
    profile->setting_groups = {"fm", "rds", "audio", "reference", "system"};
    made.profile = profile;
    made.settings.menu_all = true;
    ui.show(Page::Signal);
    ui.update(made);
    save(out, "menu-" + lang + "-factory-fm-signal");
    ui.show(Page::About);
    ui.update(made);
    save(out, "menu-" + lang + "-factory-fm-about");
    ui.show_config(0);
    ui.update(made);
    save(out, "menu-" + lang + "-factory-fm-config");
}

// The microSD card section of the settings and what a file would change.
void draw_card(Ui& ui, const Model& base, const std::string& out, const std::string& head, int& serial) {
    Model m = base;
    const auto scrolled = [](int y) { lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), y, LV_ANIM_OFF); };
    m.settings.card_enabled = false;
    const auto show = [&](const std::string& name) {
        m.card.serial = ++serial;
        ui.update(m);
        lv_obj_update_layout(lv_screen_active());
        scrolled(10000);
        save(out, head + name);
    };
    ui.show(Page::Settings);
    show("card-off");
    m.settings.card_enabled = true;
    show("card-on");
    m.settings.card_passwords = true;
    for (const auto& [note, name] : {std::pair{Text::card_no_card, "card-no-card"}, std::pair{Text::card_exported_pass, "card-saved"},
                                     std::pair{Text::card_format, "card-format"}, std::pair{Text::card_unreadable, "card-unreadable"},
                                     std::pair{Text::card_damaged, "card-damaged"}, std::pair{Text::card_family, "card-family"},
                                     std::pair{Text::card_needs_pass, "card-needs-pass"}, std::pair{Text::card_secrets_off, "card-secrets-off"}}) {
        m.card.note = note;
        m.card.failed = note != Text::card_exported_pass;
        show(name);
    }
    // a file that changes a bit of everything
    Settings now = m.settings;
    now.wifi_ssid = "Studio";
    now.wifi_password = "made-up-password";
    now.server_url = "https://synwave.local";
    now.token = "made-up-token";
    now.ews_screen = false;
    Settings file = now;
    file.language = now.language == 0 ? 1 : 0;
    file.theme = now.theme == 0 ? 1 : 0;
    file.brightness = 55;
    file.wifi_ssid = "Transmitter site";
    file.server_url = "https://site.local:8443";
    file.source = Source::Network;
    file.live_meters = false;
    file.ews_screen = true;
    const std::uint8_t salt[card::kSaltBytes] = {};
    const std::uint8_t nonce[cardcrypto::kNonceBytes] = {};
    auto loaded = std::make_shared<card::Loaded>(card::load(now, card::export_text(file, {}, salt, nonce), {}));
    m.card.note = Text::count;
    m.card.preview = loaded;
    m.card.serial = ++serial;
    ui.update(m);
    save(out, head + "card-preview");
    m.card.preview.reset();
    show("card-after");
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

    const char* const pages[] = {"status", "transmitter", "power", "fm", "dab", "alarms", "equipment",
                                 "network", "system", "update", "settings"};
    static_assert(static_cast<int>(Page::Stations) == 11, "the pages above are in the order of Page");
    constexpr int kPages = 11;
    {
        // what the screen saw of the forward power, two seconds apart
        Model m = sample();
        for (int i = 0; i < 60; ++i) {
            for (Reading& reading : m.detail.readings) {
                if (reading.id == "pa.forward_power") {
                    reading.value = std::to_string(230 + (i * 7) % 23) + " W";
                }
            }
            g_tick += 2000;
            ui.update(m);
        }
        for (const bool all : {false, true}) {
            for (const int modes : {-1, 0, kModeFm, kModeDab, kModeFm | kModeDab}) {
                for (const int purpose : {kModeFm, kModeDab, kModeFm | kModeDab}) {
                    check_menu(ui, m, purpose, modes, all);
                }
            }
        }
        check_notice(ui, sample());
        ui.update(sample());
    }
    for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
        Model m = sample();
        m.settings.language = language;
        const std::string head = std::string(kLanguages[static_cast<std::size_t>(language)]) + "_";
        for (int page = 0; page < kPages; ++page) {
            ui.show(static_cast<Page>(page));
            ui.update(m);
            save(out, head + pages[page]);
        }
        draw_front(ui, m, out, head, language < 2);
        draw_processor(ui, m, out, head);
        draw_audio(ui, m, out, head);
        draw_phones(ui, m, out, head);
        draw_clock(ui, m, out, head);
        for (std::size_t part = 1; part < kPowerParts.size(); ++part) {
            ui.show_power(part);
            ui.update(m);
            save(out, head + "power-" + std::string(kPowerParts[part].title));
        }
        Model listed = m;
        listed.code_set = true;
        listed.list_state = ListState::Ready;
        listed.list = sample_list(ListKind::Stations);
        ui.show_stations(false);
        ui.update(listed);
        save(out, head + "stations");
        ui.ask(Question::Source);
        save(out, head + "stations-question");
        listed.list = sample_list(ListKind::Inputs);
        ui.show_stations(true);
        ui.update(listed);
        save(out, head + "stations-inputs");
        Model lost = listed;
        lost.list = ListPage();
        lost.list_state = ListState::Unavailable;
        ui.update(lost);
        save(out, head + "stations-unavailable");
        Model over_usb = m;
        over_usb.server_set = false;
        over_usb.detail = Details();
        over_usb.list_usb = true;
        over_usb.list_state = ListState::Ready;
        over_usb.list = sample_list(ListKind::Alarms);
        ui.show(Page::Alarms);
        ui.update(over_usb);
        ui.update(over_usb);  // the change of source asks for the list again; the next reading has it
        save(out, head + "alarms-usb");
        for (int step = 0; step < kSetupSteps; ++step) {
            Model setup = m;
            setup.settings.setup_step = step;
            ui.show(Page::Setup);
            ui.update(setup);
            save(out, head + "setup-" + std::to_string(step + 1));
        }
        Model signed_in = m;
        signed_in.user = "maria";
        ui.show(Page::System);
        ui.update(signed_in);
        save(out, head + "system-signed-in");
        Model refused = m;
        refused.account = AccountNote::Wait;
        ui.update(refused);
        save(out, head + "system-sign-wait");
        ui.account_window(false);
        save(out, head + "sign-in");
        ui.account_window(true);
        save(out, head + "set-pin");
        // a server with PIN sign in: nobody changes anything without signing in, and a person may arm
        Model locked = m;
        locked.pin_mode = true;
        locked.air_on = true;
        locked.can_renew = false;
        locked.may_configure = false;
        locked.may_programme = false;
        ui.show(Page::Transmitter);
        ui.update(locked);
        save(out, head + "transmitter-locked");
        // stopped and muted, and a latched fault: the state in large letters
        Model idle = m;
        idle.detail.unit_state = "ARMED_MUTED";
        idle.detail.tx_state = "READY_MUTED";
        idle.detail.rf = "MUTED";
        idle.detail.order_kind = "arm";
        ui.update(idle);
        save(out, head + "transmitter-ready-muted");
        idle.detail.unit_state = "FAULT_LATCHED";
        idle.detail.tx_state = "RECOVERY_REQUIRED";
        idle.detail.rf = "FAULT-MUTED";
        idle.detail.order_status = "UNCONFIRMED";
        ui.update(idle);
        save(out, head + "transmitter-fault");
        ui.show_config(0);
        ui.update(locked);
        save(out, head + "equipment-locked");
        Model person = m;
        person.pin_mode = true;
        person.air_on = true;
        person.user = "maria";
        person.may_air = person.may_ack = person.may_clear = true;
        person.detail.boot_id = "boot";
        person.detail.alarms[0].latched = true;
        ui.show(Page::Transmitter);
        ui.update(person);
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, head + "transmitter-arm");
        Model armed = person;
        armed.detail.arm = {"arm", "digest", "LOAD", {"SENSOR_FAULT"}, true};
        armed.order = WritePhase::Done;
        ui.update(armed);
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, head + "transmitter-armed");
        ui.show(Page::Alarms);
        ui.update(person);
        save(out, head + "alarms-signed-in");
        ui.ask(Question::ClearFault);
        save(out, head + "alarms-clear-question");
        Model levelled = m;
        levelled.power = parse_power(
            R"({"status":"ok","data":{"level_db":-3,"configured_level_db":0,"target_level_db":-6,"max_level_db":-1,"reason":"week","ramping":true,"simulated":true,"timetable":{"enabled":true},"clock":{"local":"10:15","time_zone":"UTC","synchronised":true}}})");
        ui.show_power(0);
        ui.update(levelled);
        save(out, head + "power-level");
        ui.show_power(0);
        ui.show_fm(1);
        ui.update(m);
        save(out, head + "fm-audio");
        ui.show_fm(2);
        ui.update(m);
        save(out, head + "fm-rds");
        ui.show_fm(0);
        ui.show_dab(1);
        ui.update(m);
        save(out, head + "dab-services");
        ui.show_dab(2);
        ui.update(m);
        save(out, head + "dab-outputs");
        ui.show_dab(0);
        Model keyed = m;
        keyed.code_set = true;
        const std::pair<std::size_t, const char*> groups[] = {{1, "rds"}, {3, "dab"}, {6, "system"}, {kSettingGroups.size(), "limits"}};
        for (const auto& group : groups) {
            ui.show_config(group.first);
            ui.update(keyed);
            save(out, head + "equipment-" + group.second);
        }
        ui.show_config(0);
        ui.update(keyed);
        ui.edit_setting(1);
        save(out, head + "equipment-number");
        ui.show_config(3);
        ui.edit_setting(1);
        save(out, head + "equipment-enum");
        ui.show_config(1);
        ui.edit_setting(3);
        save(out, head + "equipment-text");
        ui.ask(Question::Write);
        save(out, head + "equipment-question");
        ui.show_config(0);
        ui.show_server(true);
        ui.update(m);
        save(out, head + "server-usb");
        Model over_network = m;
        over_network.settings.source = Source::Network;
        ui.update(over_network);
        save(out, head + "server");
        Model unpaired = over_network;
        unpaired.settings.cert_sha256.clear();
        unpaired.pairing = PairPhase::Failed;
        ui.update(unpaired);
        save(out, head + "server-unpaired");
        Model found = over_network;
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
        Model watching = ready;
        watching.can_stop = false;
        ui.show(Page::Status);
        ui.update(watching);
        save(out, head + "status-read-only");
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
        // history, analyzer and what to notice, with made-up answers in the shape of the server
        Model charted = m;
        charted.history = parse_history(
            R"({"status":"ok","data":{"metric_id":"pa.forward_power","instance":"1","unit":"W","origin":"SIMULATED","from":"2030-01-02T09:15:00Z",
"to":"2030-01-02T10:15:00Z","thinned":true,"points":[{"value":240,"min":238,"max":241},{"value":246},{"value":248},{"value":null},{"value":247},{"value":249,"min":247,"max":251}]}})",
            {"pa.forward_power", "1", 3600});
        ui.show_history(0, 0);
        ui.update(charted);
        save(out, head + "history");
        ui.show_history(2, 1);
        ui.update(m);
        save(out, head + "history-waiting");
        Model measured = m;
        const char* const summary = R"({"status":"ok","data":{"enabled":true,"link":"ok","reading":{"tuning":{"frequency_hz":101300000,"sample_rate_hz":2048000,"gain_db":28,"tunable":true,"spans_hz":[1024000,2048000,2400000]}},"mask":{"exceeded":false,"worst_margin_db":3.5,"worst_offset_hz":970000}}})";
        const char* const trace = R"({"status":"ok","data":{"reading":{"spectrum":{"first_offset_hz":-4000,"bin_hz":1000,"levels":[-90,-70,-30,-12,-10,-12,-31,-72,-90]}}}})";
        measured.analyzer = parse_analyzer(summary, trace,
            R"({"status":"ok","data":{"reading":{"simulated":true,"fm":{"status":"ok","carrier_offset_hz":12,"peak_deviation_hz":68000,"over_deviation":false,"pilot_deviation_hz":6750,"mpx_power_dbr":-1.5,"rds":{"pi":"2C01","ps":"SYNWAVE"}}}}})",
            false);
        measured.analyzer.waterfall = sample_waterfall();
        ui.show_fm(3);
        ui.update(measured);
        save(out, head + "fm-analyzer");
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, head + "fm-analyzer-waterfall");
        Model large = measured;
        large.analyzer.waterfall = Waterfall();
        large.analyzer.waterfall.too_large = true;
        ui.update(large);
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, head + "fm-analyzer-waterfall-too-large");
        ui.update(measured);
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, head + "fm-analyzer-tuner");
        measured.analyzer = parse_analyzer(summary, trace,
            R"({"status":"ok","data":{"reading":{"simulated":true,"dab":{"status":"ok","mer_db":31.5,"sync":{"frequency_offset_hz":4},"occupancy":{"occupied_bandwidth_hz":1536000}}}}})",
            true);
        ui.show_dab(3);
        ui.update(measured);
        save(out, head + "dab-analyzer");
        measured.analyzer = parse_analyzer(R"({"status":"ok","data":{"enabled":false,"link":"off"}})", "", "", true);
        ui.update(measured);
        save(out, head + "dab-analyzer-none");
        ui.show_fm(0);
        ui.show_dab(0);
        Model streaming = m;
        streaming.streams = sample_streams();
        ui.show_streams();
        ui.update(streaming);
        save(out, head + "streams");
        lv_obj_scroll_to_y(lv_obj_get_child(lv_screen_active(), 2), 10000, LV_ANIM_OFF);
        save(out, head + "streams-end");
        Model editing = streaming;
        editing.may_configure = true;
        editing.pin_mode = false;
        editing.user.clear();
        ui.show_streams();
        ui.update(editing);
        save(out, head + "multiplex");
        editing.streams.preview = editing.streams.stations[0];
        ui.update(editing);
        ui.station_window(0);
        save(out, head + "multiplex-station");
        ui.station_window(4);
        save(out, head + "multiplex-station-external");
        dialog_end();
        save(out, head + "multiplex-station-external-end");
        ui.network_open(false);
        save(out, head + "multiplex-network");
        ui.destination_window(0);
        save(out, head + "multiplex-destination");
        Model pins = editing;
        pins.pin_mode = true;
        pins.may_change = false;
        ui.show_streams();
        ui.update(pins);
        save(out, head + "multiplex-pin");
        ui.update(editing);
        ui.ensemble_window();
        save(out, head + "multiplex-name");
        ui.switches_window();
        save(out, head + "multiplex-functions");
        Model off = editing;
        off.streams.switches = {false, false, false, false, false, false, false};
        off.streams_write = WritePhase::Refused;
        off.streams_code = "feature_off";
        ui.show_streams();
        ui.update(off);
        save(out, head + "multiplex-off");
        ui.update(editing);
        ui.saved_window();
        save(out, head + "multiplex-saved");
        draw_chain_network(ui, editing, out, head);
        draw_analyzer(ui, m, out, head);
        ui.show_streams();
        Model unset = m;
        unset.streams = parse_streams(R"({"status":"ok","data":{"enabled":false,"report":null}})");
        ui.update(unset);
        save(out, head + "streams-not-set");
        Model noticed = m;
        noticed.streams = sample_streams();
        noticed.notices = parse_notices(
            R"({"status":"ok","data":{"override":{"actor":"maria","until":"2030-01-02T11:00:00Z"},"next":{"local":"2030-01-02 12:00"}}})",
            R"({"status":"ok","data":{"skipped":[{"name":"Night","at_utc":"2030-03-31T01:00:00Z"}]}})",
            R"({"status":"ok","data":{"encoder_connected":false,"announcements":[{"station":null,"actor":"eva","until":"2030-01-02T10:30:00Z"}],"effective":{"altered":["radiotext"],"scheduled":["ps"],"sourced":["radiotext"]},"unsupported":["rt_messages"],"active":{"preset":"Night","reason":"week"},"clock":{"now":"2030-01-02T10:15:00Z","time_zone":"UTC","synchronised":false}}})");
        noticed.detail.alarms.clear();
        ui.show(Page::Alarms);
        ui.update(noticed);
        save(out, head + "alarms-notices");
        // equipment never set up: the assistant opens by itself from the first page, once
        draw_editing(ui, m, out, head);
        draw_extras(ui, m, out, head);
        static int card_serial = 0;
        draw_card(ui, m, out, head, card_serial);
        Model fresh = m;
        fresh.commissioned = 0;
        ui.show(Page::Status);
        ui.update(fresh);
        save(out, head + "setup-offered");
        Model alone = m;
        alone.linked = false;
        alone.can_mute = false;
        alone.can_stop = false;
        alone.state = EquipmentState::Unknown;
        ui.update(alone);
        save(out, head + "status-unknown");
    }
    for (int i = 0; i < static_cast<int>(kThemes.size()); ++i) {
        Model m = sample();
        m.settings.theme = i;
        for (const Page page : {Page::Status, Page::Settings, Page::Alarms, Page::Transmitter}) {
            ui.show(page);
            ui.update(m);
            save(out, "theme" + std::to_string(i) + "_" + pages[static_cast<int>(page)]);
        }
    }
    // a finger held on a sign shows its words and gives no order; a touch gives it
    {
        ui.show(Page::Update);
        Model m = sample();
        ui.update(m);
        std::vector<lv_obj_t*> buttons;
        collect_buttons(lv_obj_get_child(lv_screen_active(), 2), buttons);
        int signs = 0;
        for (lv_obj_t* one : buttons) {
            if (lv_obj_get_child_count(one) == 2 && lv_obj_has_flag(lv_obj_get_child(one, 0), LV_OBJ_FLAG_HIDDEN)) {
                const std::uint32_t before = lv_obj_get_child_count(lv_layer_top());
                lv_obj_send_event(one, LV_EVENT_LONG_PRESSED, nullptr);
                if (lv_obj_get_child_count(lv_layer_top()) != before + 1) {
                    std::fprintf(stderr, "a finger held on a sign does not show its words\n");
                    ++g_failures;
                }
                save(out, "sign-words");
                lv_obj_send_event(one, LV_EVENT_RELEASED, nullptr);
                lv_timer_handler();
                ++signs;
                break;
            }
        }
        if (signs == 0) {
            std::fprintf(stderr, "no sign on the update page\n");
            ++g_failures;
        }
    }
    std::printf("SCREENS=%s pictures=%d\n", g_failures == 0 ? "PASS" : "FAIL", g_pictures);
    return g_failures == 0 ? 0 : 1;
}
