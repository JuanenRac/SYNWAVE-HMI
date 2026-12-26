// =============================================================================
// SYNWAVE - tests/test_extras.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include <cstdio>
#include <string>

#include "ews.hpp"
#include "extras.hpp"
#include "languages.hpp"
#include "preflight.hpp"
#include "screen_text.hpp"
#include "settings.hpp"
#include "streams.hpp"

using namespace synwave::hmi;

static int failures = 0;
#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                \
        }                                                              \
    } while (0)

int main() {
    const ReceptionView r = parse_reception(
        "{\"status\":\"ok\",\"data\":{\"enabled\":true,\"link\":\"ok\",\"reading\":{\"status\":\"receiving\",\"frames\":1200,"
        "\"control\":true,\"ensemble\":{\"eid\":57345,\"label\":\"Test\\nmux\"},\"switches\":{\"multicast\":true,\"announce\":false,"
        "\"read_labels\":true,\"format\":\"pcm\"},\"services\":[{\"sid\":\"E101\",\"label\":\"One\",\"codec\":\"HE-AAC\","
        "\"bitrate_kbps\":48,\"selected\":true,\"sending\":false,\"problem\":null},{\"label\":\"no sid\"}]}}}");
    CHECK(r.enabled && r.link == "ok" && r.status == "receiving" && r.frames == 1200 && r.control);
    CHECK(r.ensemble == "Test mux  E001" && r.multicast && !r.announce && r.read_labels && r.pcm);
    CHECK(r.services.size() == 1 && r.services[0].what == "HE-AAC  48 kbit/s" && r.services[0].selected);
    CHECK(!parse_reception("{}").enabled && parse_reception("{}").link.empty());

    CHECK(reception_body("multicast", true) == "{\"name\":\"multicast\",\"value\":true}");
    CHECK(reception_body("format", false) == "{\"name\":\"format\",\"value\":\"coded\"}");
    CHECK(reception_body("send", true, "E101") == "{\"name\":\"send\",\"value\":true,\"sid\":\"E101\"}");
    CHECK(reception_body("send", true, "E\"1").empty());

    const CalibrationView c = parse_calibration(
        "{\"status\":\"ok\",\"data\":{\"calibration_profiles\":{\"enabled\":true,\"profile\":\"roof\",\"profiles\":{\"roof\":{},\"bench\":{}}}}}");
    CHECK(c.loaded && c.enabled && c.profile == "roof" && c.profiles.size() == 2);
    CHECK(!parse_calibration("{\"status\":\"error\"}").loaded);
    CHECK(calibration_select_body("") == "{\"action\":\"select\",\"profile\":null}");
    CHECK(calibration_select_body("a\"b") == "{\"action\":\"select\",\"profile\":\"a\\\"b\"}");
    CHECK(calibration_enable_body(false) == "{\"action\":\"enable\",\"enabled\":false}");

    const ProgramsView p = parse_programs(
        "{\"status\":\"ok\",\"data\":{\"services\":[{\"unit\":\"synwave-server\",\"state\":\"running\",\"memory_bytes\":104857600,"
        "\"cpu_percent\":12.5},{\"unit\":\"synwave-encoder\",\"state\":\"not_running\",\"memory_bytes\":null,\"cpu_percent\":null},"
        "{\"unit\":\"x\",\"state\":\"unknown\"}]}}");
    CHECK(p.loaded && p.units.size() == 3);
    CHECK(p.units[0].running && p.units[0].memory_mb == 100 && p.units[0].cpu_percent == 12.5);
    CHECK(p.units[1].known && !p.units[1].running && p.units[1].memory_mb < 0);
    CHECK(!p.units[2].known);
    CHECK(parse_rds_profile("{\"status\":\"ok\",\"data\":{\"preferences\":{\"rds_profile\":\"advanced\"}}}") == 2);
    CHECK(parse_rds_profile("{\"status\":\"ok\",\"data\":{\"preferences\":{}}}") == -1);
    CHECK(rds_tab_shown(0, 0) && !rds_tab_shown(0, 1) && rds_tab_shown(1, 2) && !rds_tab_shown(1, 3) && rds_tab_shown(2, 4));
    CHECK(rds_profile_command("c1", "screen", "", 3).find("\"rds_profile\":\"complete\"") != std::string::npos);
    CHECK(rds_profile_command("c1", "screen", "", 4).find("\"rds_profile\":\"rds2\"") != std::string::npos);
    CHECK(rds_profile_command("c1", "screen", "", 5).empty());
    CHECK(rds_tab_shown(4, 5) && rds_tab_shown(4, 4) && !rds_tab_shown(3, 5) && !rds_tab_shown(0, 5));

    // the languages of a station: every code of the table once, and an unknown one is never changed by saving
    CHECK(kStationLanguageCount == 44 + 59);
    for (int code = 1; code <= 127; ++code) {
        int times = 0;
        for (const StationLanguage& language : kStationLanguages) {
            times += language.code == code ? 1 : 0;
        }
        CHECK(times == (code <= 0x2B || code >= 0x45 ? 1 : 0));
    }
    CHECK(station_language_code(station_language_line(0x56), 0) == 0x56);
    CHECK(station_language_code(station_language_line(0), 9) == 0);
    CHECK(station_language_code(station_language_line(0x40), 0x40) == 0x40);
    CHECK(station_language_options(0x40).find("\n# 64") != std::string::npos);
    CHECK(station_language_options(10).find('#') == std::string::npos);

    // the encoders a service offers and what codes each station
    const StreamsView coded = parse_streams(
        "{\"status\":\"ok\",\"data\":{\"enabled\":true,\"report\":{\"encoders\":{\"synwave\":true,\"odr\":false},"
        "\"stations\":[{\"id\":0,\"name\":\"One\",\"encoder\":\"synwave\",\"encoder_in_use\":\"synwave\"}]}}}");
    CHECK(coded.encoders.size() == 1 && coded.encoders[0] == "synwave");
    CHECK(coded.stations.size() == 1 && coded.stations[0].encoder == "synwave" && coded.stations[0].encoder_in_use == "synwave");
    CHECK(encoder_name("odr") == "ODR-AudioEnc" && encoder_name("custom") == "custom");

    // the emergency warning: off as shipped, and only what the server says
    CHECK(!Settings().ews_screen);
    const EwsView w = parse_ews("{\"status\":\"ok\",\"data\":{\"enabled\":true,\"active\":true,\"actor\":\"eva\",\"until\":\"12:00\",\"simulated\":true}}");
    CHECK(w.loaded && w.offered && w.active && w.simulated && w.actor == "eva" && w.until == "12:00");
    CHECK(!parse_ews("{\"status\":\"error\"}").loaded && !parse_ews("").offered);
    CHECK(!parse_ews("{\"status\":\"ok\",\"data\":{\"enabled\":false}}").offered);
    const std::string launch = ews_command("c1", "eva", "", true);
    CHECK(launch.find("\"action\":\"ews.start\"") != std::string::npos && launch.find("\"confirm\":true") != std::string::npos);
    CHECK(ews_command("c1", "eva", "", false).find("ews.stop") != std::string::npos);
    CHECK(ews_command("c1", "", "", true).empty() && ews_command("c1", "a\nb", "", true).empty());

    const PreflightView p2 = parse_preflight(
        "{\"status\":\"ok\",\"data\":{\"ready\":false,\"simulated\":true,\"checks\":[{\"id\":\"STATE_SAVED\",\"result\":\"PASS\"},{\"result\":\"PASS\"}]}}");
    CHECK(p2.loaded && !p2.ready && p2.simulated && p2.checks.size() == 1);
    CHECK(check_text("STATE_SAVED") == Text::val_saved && check_text("NO_LATCHED_FAULT") == Text::count);
    CHECK(result_text("BLOCK") == Text::val_block && result_text("?") == Text::count);
    return failures == 0 ? 0 : 1;
}
