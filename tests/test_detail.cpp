// =============================================================================
// SYNWAVE - tests/test_detail.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Host tests of what the pages read from the server: missing and wrong values stay missing, long texts are cut without
// breaking a letter, and the lists have a limit. Every value here is made up for the test.
#include <cstdio>
#include <string>

#include "detail.hpp"
#include "readings_view.hpp"

using namespace synwave::hmi;

static int failures = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static std::string answer(const std::string& data) { return "{\"status\":\"ok\",\"data\":" + data + "}"; }

static void without_the_system_answer_nothing_is_valid() {
    CHECK(!parse_details("", "", "").valid);
    CHECK(!parse_details("{\"status\":\"error\",\"data\":{}}", "", "").valid);
    CHECK(!parse_details("not json", "", "").valid);
}

static void what_is_missing_stays_missing() {
    const Details d = parse_details(answer("{}"), "", "nonsense", "[]", "{}");
    CHECK(d.valid);
    CHECK(!d.simulated);
    CHECK(d.tx_state.empty() && d.rf.empty() && d.mute_status.empty());
    CHECK(d.command_mute == Flag::Unread && d.rf_permit == Flag::Unread && d.rf_silent == Flag::Unread);
    CHECK(d.generation == -1);
    CHECK(d.readings.empty() && d.alarms.empty() && d.fm.empty() && d.dab.empty());
}

static void the_transmitter_and_its_readings() {
    const Details d = parse_details(
        answer("{\"health\":\"ONLINE\",\"simulated\":true,\"config_generation\":3,\"transmitter\":{\"state\":\"STOPPED\","
               "\"rf_condition\":\"MUTED\",\"transmit\":\"inhibited\",\"blockers\":[\"A\",5,\"B\"],"
               "\"mute_feedback\":{\"command_mute\":true,\"rf_permit\":false,\"rf_silent\":null},"
               "\"mute_request\":{\"status\":\"CONFIRMED\"}}}"),
        answer("{\"readings\":[{\"metric_id\":\"t\",\"value\":41.5,\"unit\":\"degC\",\"quality\":\"VALID\"},"
               "{\"metric_id\":\"f\",\"value\":null,\"unit\":\"rpm\",\"quality\":\"SENSOR_FAULT\"},{\"value\":1}]}"),
        "", "");
    CHECK(d.simulated && d.generation == 3 && d.health == "ONLINE");
    CHECK(d.tx_state == "STOPPED" && d.rf == "MUTED" && d.transmit == "inhibited" && d.mute_status == "CONFIRMED");
    CHECK(d.blockers.size() == 2 && d.blockers[1] == "B");
    CHECK(d.command_mute == Flag::Yes && d.rf_permit == Flag::No && d.rf_silent == Flag::Unread);
    CHECK(d.readings.size() == 2);
    CHECK(d.readings[0].value == "41.5 \xC2\xB0" "C");
    CHECK(d.readings[1].value.empty() && d.readings[1].quality == "SENSOR_FAULT");
}

static void active_alarms_come_first_and_the_list_has_a_limit() {
    std::string list;
    for (int i = 0; i < 30; ++i) {
        const std::string minute = (i < 10 ? "0" : "") + std::to_string(i);
        list += std::string(list.empty() ? "" : ",") + "{\"code\":\"C" + minute + "\",\"severity\":\"WARNING\",\"active\":" +
                (i == 0 ? "true" : "false") + ",\"updated_at\":\"2030-01-01T00:" + minute + ":00Z\"}";
    }
    const Details d = parse_details(answer("{}"), "", answer("{\"alarms\":[" + list + ",{\"code\":\"no state\"}]}"), "");
    CHECK(d.total_alarms == 30 && d.active_alarms == 1);
    CHECK(d.alarms.size() == kMaxAlarmRows);
    CHECK(d.alarms[0].code == "C00" && d.alarms[0].active);
    CHECK(d.alarms[1].code == "C29");
    CHECK(d.alarms[1].updated == "2030-01-01 00:29");
}

static const WaveLine* find_line(const std::vector<WaveCard>& cards, Text name) {
    for (const WaveCard& card : cards) {
        for (const WaveLine& line : card.lines) {
            if (line.name == name) {
                return &line;
            }
        }
    }
    return nullptr;
}

static void fm_says_what_it_has_and_no_more() {
    const std::vector<FmChannel> fm = parse_fm(answer(
        "{\"channels\":[{\"channel\":1,\"origin\":\"SIMULATED\",\"quality\":\"VALID\",\"frequency_hz\":100500000,\"on_air\":null,"
        "\"input\":{\"silence\":true,\"level_left_dbfs\":-12.34,\"level_right_dbfs\":null},"
        "\"mpx\":{\"spectrum\":{\"start_hz\":0,\"step_hz\":500,\"level_db\":[-70,-12,999]}},"
        "\"rds\":{\"enabled\":false,\"ps\":null}},{\"channel\":99}]}"));
    CHECK(fm.size() == 1 && !fm[0].hardware);
    CHECK(find_line(fm[0].signal, Text::w_frequency)->value == "100.500 MHz");
    CHECK(find_line(fm[0].signal, Text::w_on_air)->value == "-" && !find_line(fm[0].signal, Text::w_on_air)->word);
    CHECK(find_line(fm[0].signal, Text::w_deviation)->value == "-");
    CHECK(find_line(fm[0].audio, Text::w_levels)->value == "-12.3 / - dBFS");
    CHECK(find_line(fm[0].audio, Text::w_silence)->yes && find_line(fm[0].audio, Text::w_silence)->warn);
    CHECK(find_line(fm[0].rds, Text::rds_on)->word && !find_line(fm[0].rds, Text::rds_on)->yes);
    CHECK(find_line(fm[0].rds, Text::rds_ps)->value == "-");
    CHECK(fm[0].spectrum.size() == 3 && fm[0].spectrum[2] == 40.0f && fm[0].step_hz == 500);
    CHECK(parse_fm("").empty() && parse_fm("{\"status\":\"error\"}").empty());
}

static void dab_services_carry_their_sub_channels() {
    const std::vector<DabChannel> dab = parse_dab(answer(
        "{\"channels\":[{\"channel\":2,\"origin\":\"HARDWARE\",\"block\":\"12C\",\"fic\":{\"fibs\":30,\"crc_errors\":2},"
        "\"subchannels\":[{\"id\":0,\"size_cu\":96,\"bitrate_kbps\":128,\"protection\":{\"profile\":\"EEP_A\",\"level\":3}}],"
        "\"services\":[{\"sid\":\"4FF1\",\"label\":\"One\",\"subchannel_ids\":[0,7]}],"
        "\"eti\":{\"active\":true,\"frames\":null}}]}"));
    CHECK(dab.size() == 1 && dab[0].hardware && dab[0].number == 2);
    CHECK(find_line(dab[0].multiplex, Text::w_fic_errors)->warn);
    CHECK(dab[0].services.size() == 1 && dab[0].services[0].of == "One");
    CHECK(find_line(dab[0].services, Text::subchannels)->value == "0: 128 kbit/s, 96 CU, EEP_A 3");
    CHECK(find_line(dab[0].outputs, Text::w_frames)->value == "-");
}

static void a_new_start_or_generation_asks_for_the_configuration_again() {
    const std::string first = configuration_of("{\"system_boot_id\":\"a\",\"config_generation\":1}");
    CHECK(first == "a/1");
    CHECK(configuration_of("{\"system_boot_id\":\"b\",\"config_generation\":1}") != first);
    CHECK(configuration_of("{\"system_boot_id\":\"a\",\"config_generation\":2}") != first);
    CHECK(configuration_of("").empty());
}

static void readings_are_marked_and_never_zero() {
    const Details d = parse_details(
        answer("{}"),
        answer("{\"readings\":["
               "{\"metric_id\":\"pa.forward_power\",\"instance\":\"1\",\"value\":250,\"unit\":\"W\",\"quality\":\"VALID\",\"origin\":\"HARDWARE\"},"
               "{\"metric_id\":\"pa.forward_power\",\"instance\":\"2\",\"value\":null,\"unit\":\"W\",\"quality\":\"SENSOR_FAULT\",\"origin\":\"HARDWARE\"},"
               "{\"metric_id\":\"pa.vswr\",\"value\":1.25,\"unit\":\"ratio\",\"quality\":\"VALID\",\"origin\":\"SIMULATED\"},"
               "{\"metric_id\":\"psu.dc_ok\",\"value\":1,\"unit\":\"bool\",\"quality\":\"VALID\"},"
               "{\"metric_id\":\"frequency.carrier\",\"value\":100500000,\"unit\":\"Hz\",\"quality\":\"VALID\",\"origin\":\"HARDWARE\"},"
               "{\"metric_id\":\"frequency.reference_source\",\"value\":1,\"unit\":\"enum\",\"quality\":\"VALID\",\"origin\":\"HARDWARE\"}]}"),
        "", "");
    CHECK(d.readings.size() == 6);
    const Tile power = tile_of(d, "pa.forward_power", 0);
    CHECK(power.value == "250 W / -" && power.note == "Sensor fault" && power.warn);
    const Tile vswr = tile_of(d, "pa.vswr", 0);
    CHECK(vswr.value == "1.25" && vswr.note == "Simulated data" && vswr.warn);
    CHECK(reading_value(d.readings[3], 0) == "Yes");
    CHECK(reading_note(d.readings[3], 0) == "Simulated data");  // no origin is not a reading of hardware
    const Tile carrier = tile_of(d, "frequency.carrier", 0);
    CHECK(carrier.value == "100.50 MHz" && carrier.note.empty() && !carrier.warn);
    CHECK(reading_value(d.readings[5], 0) == "GNSS");
    const Tile absent = tile_of(d, "supply.total_power", 0);
    CHECK(absent.value == "-" && absent.warn);
    CHECK(quantity_name("pa.forward_power", 1) == "Potencia directa");
    CHECK(quantity_name("not.known", 1) == "not.known");
    CHECK(group_name("psu", 1) == "Fuentes de alimentaci\xC3\xB3n");
    CHECK(in_part(d.readings[0], kPowerParts[0]) && !in_part(d.readings[0], kPowerParts[1]));
    CHECK(in_part(d.readings[3], kPowerParts[1]) && in_part(d.readings[4], kPowerParts[3]));
}

static void texts_and_numbers() {
    CHECK(shown_text("a\nb") == "a b");
    // a two byte letter that would be cut is left out whole
    CHECK(shown_text("ab\xC3\xA9", 3) == "ab");
    CHECK(shown_number(48000) == "48000");
    CHECK(shown_number(0.03) == "0.03");
    CHECK(shown_time("2030-01-02T03:04:05.000Z") == "2030-01-02 03:04");
    CHECK(shown_time("soon") == "soon");
    CHECK(shown_uptime(59) == "0 min");
    CHECK(shown_uptime(3 * 3600 + 25 * 60) == "3 h 25 min");
    CHECK(shown_uptime(26 * 3600) == "1 d 2 h 0 min");
    CHECK(parse_server_version("{\"version\":\"0.0.2\"}") == "0.0.2");
    CHECK(parse_server_version("").empty());
}

int main() {
    without_the_system_answer_nothing_is_valid();
    what_is_missing_stays_missing();
    the_transmitter_and_its_readings();
    active_alarms_come_first_and_the_list_has_a_limit();
    fm_says_what_it_has_and_no_more();
    dab_services_carry_their_sub_channels();
    readings_are_marked_and_never_zero();
    a_new_start_or_generation_asks_for_the_configuration_again();
    texts_and_numbers();
    std::printf("%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
