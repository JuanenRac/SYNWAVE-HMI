// =============================================================================
// SYNWAVE - tests/test_detail.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Host tests of what the pages read from the server: missing and wrong values stay missing, long texts are cut without
// breaking a letter, and the lists have a limit. Every value here is made up for the test.
#include <cstdio>
#include <string>

#include "config_form.hpp"
#include "detail.hpp"
#include "monitor.hpp"
#include "readings_view.hpp"
#include "simulated.hpp"
#include "streams.hpp"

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

    // the time left without a reference and the local only lock
    const auto with = [](const std::string& tx) { return parse_details(answer("{\"transmitter\":{" + tx + "}}"), "", ""); };
    CHECK(with("").holdover.empty() && with("").local_lock == LocalLock::Unsaid);
    CHECK(with("\"reference\":{\"lost_at\":null,\"remaining_s\":{\"fm\":null,\"dab\":null}}").holdover.empty());
    CHECK(with("\"reference\":{\"lost_at\":\"2030-01-02T10:00:00Z\",\"remaining_s\":{\"fm\":3661,\"dab\":59}}").holdover ==
          "FM 1:01:01   DAB 0:00:59");
    CHECK(with("\"local_only\":{\"locked\":false,\"readable\":true}").local_lock == LocalLock::Off);
    CHECK(with("\"local_only\":{\"locked\":true,\"readable\":true}").local_lock == LocalLock::Set);
    CHECK(with("\"local_only\":{\"locked\":false,\"readable\":false}").local_lock == LocalLock::Unreadable);
    CHECK(with("\"local_only\":{\"readable\":true}").local_lock == LocalLock::Set);

    // where the unit is and the last order to arm or activate, given elsewhere
    CHECK(with("").unit_state.empty() && with("").order_kind.empty());
    CHECK(with("\"canonical_state\":\"ARMED_MUTED\"").unit_state == "ARMED_MUTED");
    const Details refused = with("\"tx_request\":{\"kind\":\"arm\",\"status\":\"REFUSED\",\"detail\":\"no reference\"}");
    CHECK(refused.order_kind == "arm" && refused.order_status == "REFUSED" && refused.order_detail == "no reference");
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

static void history_analyzer_and_notices() {
    CHECK(utc_minus("2030-01-02T03:04:05.000Z", 3600) == "2030-01-02T02:04:05Z");
    CHECK(utc_minus("2030-03-01T00:00:00Z", 24 * 3600) == "2030-02-28T00:00:00Z");
    CHECK(utc_minus("2028-03-01T00:00:00Z", 24 * 3600) == "2028-02-29T00:00:00Z");
    CHECK(utc_minus("2030-01-03T00:00:00Z", 7 * 24 * 3600) == "2029-12-27T00:00:00Z");
    CHECK(utc_minus("soon", 1).empty());
    const HistoryAsk asked{"pa.vswr", "1", 3600};
    CHECK(history_path(asked, "2030-01-02T03:00:00Z") ==
          "/api/v1/history?metric_id=pa.vswr&instance=1&from=2030-01-02T02:00:00Z&limit=240");
    CHECK(history_path(asked, "").empty());
    CHECK(history_path({"a&b", "", 3600}, "2030-01-02T03:00:00Z").empty());
    const HistoryView h = parse_history(answer("{\"metric_id\":\"pa.vswr\",\"instance\":\"1\",\"unit\":\"ratio\",\"origin\":\"SIMULATED\","
                                               "\"thinned\":true,\"points\":[{\"value\":1.5,\"min\":1,\"max\":2},{\"value\":null},{\"value\":3}]}"),
                                        asked);
    CHECK(h.loaded && h.any && h.simulated && h.thinned && h.values.size() == 3 && h.low == 1 && h.high == 3);
    CHECK(h.values[1] != h.values[1]);  // no value is no value, never 0
    CHECK(!parse_history(answer("{\"metric_id\":\"pa.vswr\",\"points\":[]}"), asked).loaded);  // another instance
    CHECK(!parse_history("", asked).loaded);

    const std::string on = answer("{\"enabled\":true,\"link\":\"ok\",\"mask\":{\"exceeded\":null}}");
    const std::string fm = answer("{\"reading\":{\"simulated\":true,\"fm\":{\"status\":\"ok\",\"peak_deviation_hz\":68000,\"rds\":{\"ps\":\"SYNWAVE\"}}}}");
    const std::string trace = answer("{\"reading\":{\"spectrum\":{\"first_offset_hz\":-1000,\"bin_hz\":1000,\"levels\":[-80,-20,-200]}}}");
    const AnalyzerView a = parse_analyzer(on, trace, fm, false);
    CHECK(a.enabled && a.has_reading && a.simulated && a.cards.size() == 2 && a.spectrum.size() == 3);
    CHECK(a.cards[0].lines[0].value == "-" && a.cards[0].lines[1].value == "68000 Hz" && a.cards[1].lines[1].value == "SYNWAVE");
    CHECK(a.spectrum[2] == -120.0f && a.span == "-1 ... 1 kHz");
    CHECK(!parse_analyzer(answer("{\"enabled\":false,\"link\":\"off\"}"), trace, fm, false).has_reading);
    const AnalyzerView lost = parse_analyzer(answer("{\"enabled\":true,\"link\":\"unreachable\"}"), trace, fm, false);
    CHECK(lost.loaded && !lost.has_reading && lost.cards.empty() && lost.spectrum.empty());
    CHECK(!parse_analyzer("", "", "", true).loaded);

    const Notices n = parse_notices(answer("{\"override\":{\"actor\":\"maria\",\"until\":null},\"next\":{\"local\":\"2030-01-02 08:00\"}}"),
                                    answer("{\"skipped\":[{\"name\":\"Night\",\"at_utc\":\"2030-03-31T01:00:00Z\"}]}"),
                                    answer("{\"encoder_connected\":false,\"announcements\":[{\"station\":null,\"actor\":\"eva\"}],"
                                           "\"effective\":{\"altered\":[\"radiotext\"]}}"));
    CHECK(n.programme && n.rds && n.override_by == "maria" && n.override_until.empty() && n.next_change == "2030-01-02 08:00");
    CHECK(n.skipped.size() == 1 && n.traffic.size() == 1 && n.altered.size() == 1 && !n.encoder_connected);
    const Notices none = parse_notices("", "", "");
    CHECK(!none.programme && !none.rds && none.preset.empty() && none.preset_reason == Text::count);
    const Notices editor = parse_notices("", "", answer(
        "{\"effective\":{\"scheduled\":[\"ps\"],\"sourced\":[\"radiotext\"]},\"unsupported\":[\"rt_messages\"],"
        "\"active\":{\"preset\":\"Night\",\"reason\":\"week\"},"
        "\"clock\":{\"now\":\"2030-01-02T10:15:00Z\",\"time_zone\":\"UTC\",\"synchronised\":false}}"));
    CHECK(editor.preset == "Night" && editor.preset_reason == Text::nt_by_week && !editor.clock.empty());
    CHECK(editor.scheduled.size() == 1 && editor.sourced.size() == 1 && editor.unsupported.size() == 1);
    CHECK(parse_notices("", "", answer("{\"clock\":{\"synchronised\":true}}")).clock.empty());

    CHECK(!parse_power("").valid && !parse_power(answer("{\"reason\":\"week\"}")).valid);
    const PowerView power = parse_power(answer(
        "{\"level_db\":-3,\"configured_level_db\":0,\"target_level_db\":-6,\"max_level_db\":null,\"reason\":\"clock\","
        "\"ramping\":true,\"simulated\":true,\"timetable\":{\"enabled\":true},"
        "\"clock\":{\"local\":\"10:15\",\"time_zone\":\"UTC\",\"synchronised\":false}}"));
    CHECK(power.valid && power.level == "-3.0 dB" && power.target == "-6.0 dB" && power.ceiling.empty());
    CHECK(power.reason == Text::pw_held_clock && power.ramping && power.timetable_on && power.simulated && !power.clock.empty());
}

static void an_arming_is_shown_only_whole() {
    const auto with = [](const std::string& arm) {
        return parse_details("{\"status\":\"ok\",\"system_boot_id\":\"boot-1\",\"data\":{\"transmitter\":{" + arm + "}}}", "",
                             "{\"status\":\"ok\",\"data\":{\"alarms\":[{\"alarm_id\":\"a-1\",\"active\":true}]}}");
    };
    const Details d = with("\"arm\":{\"arm_id\":\"arm-1\",\"summary_digest\":\"abc\",\"summary\":{\"destination\":\"LOAD\","
                           "\"warnings\":[\"SENSOR_FAULT\"],\"simulated\":true}}");
    CHECK(d.boot_id == "boot-1" && d.arm.id == "arm-1" && d.arm.digest == "abc" && d.arm.destination == "LOAD");
    CHECK(d.arm.warnings.size() == 1 && d.arm.simulated);
    CHECK(d.alarms.size() == 1 && d.alarms[0].id == "a-1");
    CHECK(with("\"arm\":{\"arm_id\":\"arm-1\",\"summary\":{}}").arm.id.empty());
    CHECK(with("\"arm\":{\"arm_id\":\"arm-1\",\"summary_digest\":\"abc\"}").arm.id.empty());
    CHECK(with("\"state\":\"STOPPED\"").arm.id.empty());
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
    CHECK(vswr.value == "1.25" && vswr.note.empty() && !vswr.warn);  // simulated is said once, elsewhere
    CHECK(reading_value(d.readings[3], 0) == "Yes");
    CHECK(reading_note(d.readings[3], 0).empty() && details_simulated(d));  // no origin is not a reading of hardware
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

static void settings_in_force_and_what_may_be_typed() {
    const SettingsView view = parse_settings(answer(
        "{\"generation\":7,\"rf_off\":null,\"can_rollback\":true,\"values\":{\"fm.2.frequency_hz\":100500000,"
        "\"fm.2.rds_ps\":\"A\\\"B\",\"fm.2.enabled\":false,\"odd\":[]}}"));
    CHECK(view.valid && view.generation == 7 && !view.rf_off && view.can_rollback && view.values.size() == 3);
    CHECK(!parse_settings("").valid && !parse_settings(answer("{}")).valid);
    CHECK(!view.history_space.valid && history_space_line(view.history_space, 0).empty());
    const SettingsView kept = parse_settings(answer(
        "{\"generation\":1,\"values\":{},\"history_space\":{\"bytes_per_day\":3000000,\"used_bytes\":2000,\"days_max\":40}}"));
    CHECK(kept.history_space.valid && kept.history_space.days_max == 40);
    CHECK(history_space_line(kept.history_space, 0) == "History: 2.0 kB on disk, 3.0 MB a day. Room for up to 40 days.");
    CHECK(!parse_settings(answer("{\"generation\":1,\"values\":{},\"history_space\":null}")).history_space.valid);
    CHECK(!parse_settings(answer("{\"generation\":1,\"values\":{},\"history_space\":{\"used_bytes\":-1}}")).history_space.valid);
    CHECK(size_words(0) == "0 B" && size_words(999999) == "1.0 MB" && size_words(32e9) == "32 GB");
    CHECK(channelled("fm") && !channelled("system"));
    const std::vector<Field> fm = fields_of("fm", 2, 1);
    const Field& frequency = fm[1];
    CHECK(frequency.key == "fm.2.frequency_hz" && in_mhz(frequency) && frequency.apply == Apply::RfOff && !frequency.programme);
    CHECK(shown_setting(fm[0], view, 0) == "No");
    CHECK(shown_setting(frequency, view, 0) == "100.50 MHz" && editable(frequency, view) == "100.5");
    CHECK(literal_of(frequency, "100.5") == std::optional<std::string>("100500000"));
    CHECK(!literal_of(frequency, "87.4") && !literal_of(frequency, "108.1") && !literal_of(frequency, "100.505"));
    CHECK(!literal_of(frequency, "") && !literal_of(frequency, "nan") && !literal_of(frequency, "100.5x"));
    const std::vector<Field> rds = fields_of("rds", 2, 0);
    for (const Field& field : rds) {
        if (field.key == "fm.2.rds_ps") {
            CHECK(field.programme && shown_setting(field, view, 0) == "A\"B");
            CHECK(literal_of(field, "A\"B") == std::optional<std::string>("\"A\\\"B\""));
            CHECK(!literal_of(field, "NINE CHAR"));
        }
        if (field.key == "fm.2.rds_pi") {
            CHECK(literal_of(field, "2C01") && !literal_of(field, "2C0") && !literal_of(field, "ZZZZ"));
        }
        if (field.key == "fm.2.rds_af_mhz") {
            CHECK(literal_of(field, "") && literal_of(field, "88.1, 100.5") && !literal_of(field, "88.1,") &&
                  !literal_of(field, "50"));
        }
    }
    for (const Field& field : fields_of("dab", 1, 0)) {
        if (field.key == "dab.1.block") {
            CHECK(options_of(field).size() == 38 && literal_of(field, "12C") == std::optional<std::string>("\"12C\""));
            CHECK(!literal_of(field, "14A"));
        }
    }
    const std::vector<Field> limits = limit_fields(0, 0);
    CHECK(limits.size() == 7 && limits[0].key == "alarm.pa.forward_power.low_alarm" && limits[5].unit == "ms");
    CHECK(shown_setting(limits[0], view, 0) == "-");
}

static void a_change_is_a_command_and_the_answer_is_read() {
    CHECK(settings_command("c", "ana", "2030-01-01T00:00:00Z", 7, "fm.1.frequency_hz", "100500000", true) ==
          "{\"command_id\":\"c\",\"actor\":\"ana\",\"target\":\"settings\",\"action\":\"settings.write\","
          "\"timestamp_utc\":\"2030-01-01T00:00:00Z\",\"parameters\":{\"base_generation\":7,"
          "\"changes\":{\"fm.1.frequency_hz\":100500000},\"confirm\":true}}");
    CHECK(settings_command("c", "ana", "", 7, "", "", true).find("settings.rollback") != std::string::npos);
    CHECK(settings_command("c", "ana", "", 7, "", "", true).find("changes") == std::string::npos);
    CHECK(parse_write("{\"status\":\"ok\"}").done);
    CHECK(!parse_write("").done && parse_write("").why.empty());
    CHECK(renew_note("{\"status\":\"ok\"}") == RenewNote::None && renew_note("") == RenewNote::Refused);
    CHECK(renew_note("{\"status\":\"error\",\"error\":{\"code\":\"INVALID_STATE\",\"details\":{\"reason\":\"dab_needs_reference\"}}}") ==
          RenewNote::DabWaits);
    const WriteResult refused = parse_write(
        "{\"status\":\"error\",\"error\":{\"code\":\"INVALID_STATE\",\"details\":{\"errors\":[{\"reason\":\"only with RF off\"}]}}}");
    CHECK(!refused.done && refused.why == "INVALID_STATE: only with RF off");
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

static void streaming_stations_show_what_the_server_said() {
    CHECK(!parse_streams("").loaded);
    CHECK(!parse_streams("not json").loaded);
    CHECK(!parse_streams("{\"status\":\"error\",\"data\":{\"enabled\":false}}").loaded);
    CHECK(!parse_streams(answer("{}")).loaded);
    // enabled and no report, or a report without its list, is not an answer to show
    CHECK(!parse_streams(answer("{\"enabled\":true,\"report\":null}")).loaded);
    CHECK(!parse_streams(answer("{\"enabled\":true,\"report\":{}}")).loaded);
    const StreamsView none = parse_streams(answer("{\"enabled\":false,\"report\":null}"));
    CHECK(none.loaded && !none.enabled && none.stations.empty());

    const StreamsView bare = parse_streams(answer("{\"enabled\":true,\"report\":{\"stations\":[{}]}}"));
    CHECK(bare.loaded && bare.enabled && bare.block.empty() && bare.chain.empty());
    CHECK(bare.used_cu == -1 && bare.total_cu == -1 && bare.stations.size() == 1);
    CHECK(bare.stations[0].id == -1 && bare.stations[0].enabled && bare.stations[0].on_air.empty());
    CHECK(!bare.stations[0].peak_left && !bare.stations[0].rms_right && bare.stations[0].alarms.empty());

    const StreamsView full = parse_streams(answer(
        "{\"enabled\":true,\"report\":{\"channel\":\"5A\",\"ensemble\":{\"label\":\"Test\"},\"chain\":{\"state\":\"running\"},"
        "\"capacity\":{\"used\":288,\"total\":864},"
        "\"alarms\":[{\"code\":\"CHAIN\",\"severity\":\"critical\"},{\"code\":\"SILENCE\",\"severity\":\"critical\",\"station\":0}],"
        "\"stations\":[5,{\"id\":0,\"name\":\"One\",\"on_air\":\"backup\",\"title\":\"a\\nb\",\"enabled\":false,"
        "\"levels\":{\"peak_l\":-7.5,\"peak_r\":null,\"rms_l\":-900,\"rms_r\":\"loud\"},"
        "\"alarms\":[{\"code\":\"BACKUP\",\"severity\":\"warning\"}]}]}}"));
    CHECK(full.loaded && full.block == "5A" && full.ensemble == "Test" && full.chain == "running");
    CHECK(full.used_cu == 288 && full.total_cu == 864);
    // the alarm of one station is listed with that station, not with the multiplex
    CHECK(full.alarms.size() == 1 && full.alarms[0].code == "CHAIN" && full.alarms[0].critical);
    CHECK(full.stations.size() == 1);
    const StreamStation& one = full.stations[0];
    CHECK(one.id == 0 && one.name == "One" && one.on_air == "backup" && one.title == "a b" && !one.enabled);
    CHECK(one.peak_left && *one.peak_left == -7.5f && !one.peak_right);
    CHECK(one.rms_left && *one.rms_left == -200.0f && !one.rms_right);
    CHECK(one.alarms.size() == 1 && one.alarms[0].code == "BACKUP" && !one.alarms[0].critical);

    // both lists have a limit
    std::string many = "{\"enabled\":true,\"report\":{\"stations\":[";
    for (int i = 0; i < 40; ++i) {
        many += std::string(i == 0 ? "" : ",") + "{\"id\":" + std::to_string(i) + ",\"alarms\":[";
        for (int j = 0; j < 12; ++j) {
            many += std::string(j == 0 ? "" : ",") + "{\"code\":\"X\"}";
        }
        many += "]}";
    }
    const StreamsView limited = parse_streams(answer(many + "]}}"));
    CHECK(limited.stations.size() == kMaxStations && limited.stations[0].alarms.size() == kMaxStationAlarms);
}

static void the_loudness_leveller_of_the_multiplex() {
    const StreamsView with = parse_streams(answer(
        "{\"enabled\":true,\"report\":{\"leveller\":\"\",\"levellers\":{\"synwave\":true,\"loudnorm\":false},"
        "\"alarms\":[{\"code\":\"LEVELLER_FALLBACK\",\"severity\":\"warning\"}],"
        "\"stations\":[{\"id\":1,\"leveller\":\"loudnorm\",\"leveller_in_use\":\"synwave\"},{\"id\":2}]}}"));
    CHECK(with.leveller && with.leveller->empty() && with.leveller_synwave && !with.leveller_loudnorm);
    CHECK(with.stations[0].leveller == "loudnorm" && with.stations[0].leveller_in_use == "synwave");
    CHECK(with.stations[1].leveller.empty() && with.stations[1].leveller_in_use.empty());
    CHECK(with.alarms.size() == 1 && station_alarm_text(with.alarms[0].code) == Text::al_leveller);
    // a service that says nothing about it offers no choice
    const StreamsView without = parse_streams(answer("{\"enabled\":true,\"report\":{\"stations\":[]}}"));
    CHECK(!without.leveller && without.leveller_synwave && without.leveller_loudnorm);
    CHECK(leveller_name("loudnorm", 0) == "FFmpeg loudnorm" && leveller_name("synwave", 1) == "SYNWAVE (ligero)");
    CHECK(leveller_name("other", 0) == "other");
    CHECK(stations_path("/api/stations/leveller"));
}

static void the_multiplex_editor_data() {
    StreamsView view = parse_streams(answer(
        "{\"enabled\":true,\"report\":{\"output\":false,\"setup\":{\"name\":\"Sunday\",\"modified\":false},"
        "\"setups\":[{\"name\":\"Sunday\",\"stations\":1,\"used_cu\":72},7],\"ensemble\":{\"label\":\"T\",\"id\":\"E1C1\",\"ecc\":\"E2\"},"
        "\"stations\":[{\"id\":2,\"codec\":\"dab\",\"bitrate_kbps\":128,\"protection\":2,\"capacity_units\":116}]}}"));
    CHECK(view.editable && !view.output && view.setup == "Sunday" && !view.modified && view.eid == "E1C1" && view.saved.size() == 1);
    CHECK(view.stations[0].codec == "dab" && view.stations[0].capacity_units == 116);
    CHECK(apply_levels(answer("{\"report\":{\"stations\":[],\"preview\":{\"url\":\"http://a/b\",\"on_air\":\"main\",\"levels\":{\"peak_l\":-9}}}}"), view));
    CHECK(view.preview && view.preview->url == "http://a/b" && view.preview->peak_left && !view.preview->peak_right);
    CHECK(apply_levels(answer("{\"report\":{\"stations\":[{\"id\":2,\"levels\":{\"peak_l\":-3,\"hold_l\":-1,\"clip_l\":true}}]}}"), view));
    CHECK(view.stations[0].peak_left && view.stations[0].hold_left && view.stations[0].clip_left && !view.stations[0].peak_right);
    // no answer is no level, never the last one
    CHECK(!apply_levels("", view) && !view.stations[0].peak_left && !view.stations[0].clip_left);
    const Refusal refused = parse_refusal("{\"status\":\"error\",\"error\":{\"code\":\"INVALID_SCHEMA\",\"details\":{\"code\":\"capacity\",\"field\":\"bitrate_kbps\"}}}");
    CHECK(!refused.done && refused.code == "capacity" && refused.field == "bitrate_kbps");
    CHECK(parse_refusal("{\"status\":\"ok\"}").done && !parse_refusal("").done);
    CHECK(stations_path("/api/stations/3/delete") && !stations_path("/api/v1/me") && !stations_path("/api/stations/../v1"));
}

static void stream_words_and_meters() {
    CHECK(source_text("main") == Text::st_main && source_text("silence") == Text::w_silence);
    CHECK(source_text("other") == Text::count);
    // the multiplexer is named and its state said in every language; an unknown state is never taken as running
    CHECK(chain_text("starting") == Text::mux_starting && chain_text("running") == Text::mux_running);
    CHECK(chain_text("degraded") == Text::mux_degraded && chain_text("stopped") == Text::mux_stopped);
    CHECK(chain_text("") == Text::count && chain_text("Running") == Text::count && chain_text("waiting") == Text::count);
    const auto words = [](Text text, int language) { return std::string(kTexts[static_cast<std::size_t>(text)].words[static_cast<std::size_t>(language)]); };
    CHECK(words(Text::mux_name, 1) == "Multiplexor" && words(Text::mux_running, 1) == "en marcha");
    for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
        for (const Text text : {Text::mux_name, Text::mux_starting, Text::mux_running, Text::mux_degraded, Text::mux_stopped}) {
            CHECK(!words(text, language).empty());
        }
    }
    CHECK(station_alarm_text("MUX_INPUT") == Text::al_mux_input && station_alarm_text("NEW") == Text::count);
    CHECK(meter_of(std::nullopt) == 0 && meter_of(-200.0f) == 0 && meter_of(-60.0f) == 0);
    CHECK(meter_of(-30.0f) == 50 && meter_of(0.0f) == 100 && meter_of(12.0f) == 100);
}

static std::string waterfall_row(int sequence, const std::string& levels, const std::string& more) {
    return "{\"sequence\":" + std::to_string(sequence) + ",\"levels\":[" + levels + "]" + more + "}";
}

static void a_waterfall_too_large_is_said_and_a_state_is_named() {
    std::string rows;
    for (int i = 1; i <= 512; ++i) {
        rows += std::string(i == 1 ? "" : ",") + waterfall_row(i, "-60", "");
    }
    const Waterfall most = parse_waterfall(answer("{\"reading\":{\"rows\":[" + rows + "]}}"));
    CHECK(!most.too_large && most.rows == kWaterfallRows);
    const Waterfall more = parse_waterfall(answer("{\"reading\":{\"rows\":[" + rows + "," + waterfall_row(513, "-60", "") + "]}}"));
    CHECK(more.too_large && more.rows == 0);
    std::string levels = "-60";
    for (int i = 0; i < 16384; ++i) {
        levels += ",-60";
    }
    CHECK(parse_waterfall(answer("{\"reading\":{\"rows\":[" + waterfall_row(1, levels, "") + "]}}")).too_large);
    CHECK(!parse_waterfall("not json").too_large);

    CHECK(state_name("TX_ACTIVE", 1) == kStateNames[10].name[1] && !state_name("TX_ACTIVE", 1).empty());
    CHECK(!state_name("ARMED_MUTED", 0).empty());
    CHECK(state_name("NEW_STATE", 0).empty() && state_name("", 0).empty());
}

static void the_words_of_the_server_are_said_in_the_language_of_the_screen() {
    for (const char* code : {"STOPPED", "VALIDATING", "PREPARING", "READY_MUTED", "STOPPING", "FAULT_MUTED",
                             "RECOVERY_REQUIRED", "MUTED", "ACTIVE", "FAULT-MUTED", "UNKNOWN", "inhibited", "arm",
                             "activate", "REQUESTED", "CONFIRMED", "UNCONFIRMED", "REFUSED", "INFO", "WARNING", "ERROR",
                             "CRITICAL", "primary", "backup", "emergency", "none", "ok", "lost", "blocked"}) {
        for (int language = 0; language < static_cast<int>(kLanguages.size()); ++language) {
            CHECK(!server_word(code, language).empty());
        }
    }
    CHECK(server_word("STOPPED", 1) == "Detenido");
    CHECK(server_word("TX_ACTIVE", 1).empty() && !state_name("TX_ACTIVE", 1).empty());  // the catalog has it
    CHECK(server_word("NEW_WORD", 0).empty() && server_word("", 0).empty());
}

static void the_meters_take_only_the_levels_the_server_said() {
    const auto fm = parse_fm(answer("{\"channels\":[{\"channel\":1,\"input\":{\"level_left_dbfs\":-12,\"peak_left_dbfs\":-6}},"
                                    "{\"channel\":2,\"input\":{}}]}"));
    CHECK(fm.size() == 2);
    CHECK(fm[0].audio.front().meters);
    CHECK(fm[0].audio.front().level[0] == -12.0f && fm[0].audio.front().peak[0] == -6.0f);
    CHECK(!fm[0].audio.front().level[1].has_value() && !fm[0].audio.front().peak[1].has_value());
    CHECK(!fm[1].audio.front().meters);
}

static void the_waterfall_is_newest_first_and_of_one_tuning() {
    const auto of = [](const std::string& rows) { return parse_waterfall(answer("{\"reading\":{\"rows\":[" + rows + "]}}")); };
    CHECK(parse_waterfall("").rows == 0);
    CHECK(parse_waterfall("not json").rows == 0);
    CHECK(parse_waterfall(answer("{\"reading\":null}")).rows == 0);
    CHECK(of("").rows == 0);
    CHECK(of(waterfall_row(1, "", "")).rows == 0);
    CHECK(of("{\"sequence\":1}").rows == 0);
    // an array of levels that never ends is not read
    CHECK(parse_waterfall("{\"status\":\"ok\",\"data\":{\"reading\":{\"rows\":[{\"levels\":[1,2").rows == 0);

    // the server lists the oldest first; -110 dBFS and below is 0, -10 and above 255, null the floor
    const Waterfall two = of(waterfall_row(7, "-110,-110,-110", ",\"simulated\":false") + "," +
                             waterfall_row(8, " -10 , null , 5 ", ",\"simulated\":false"));
    CHECK(two.rows == 2 && two.cols == 3 && two.sequence == 8 && !two.simulated);
    CHECK(two.cells == std::vector<std::uint8_t>({255, 0, 255, 0, 0, 0}));

    // a row that does not say it is measured is taken as simulated
    CHECK(of(waterfall_row(1, "-60", "")).simulated);

    // rows of another tuning or size than the newest one are left out
    const Waterfall tuned = of(waterfall_row(1, "-60,-60", ",\"center_hz\":1000") + "," +
                               waterfall_row(2, "-60,-60", ",\"center_hz\":2000"));
    CHECK(tuned.rows == 1 && tuned.sequence == 2);
    CHECK(of(waterfall_row(1, "-60", "") + "," + waterfall_row(2, "-60,-60", "")).rows == 1);

    // a wide spectrum is reduced to the strongest of each stretch, and only the latest rows are kept
    std::string wide;
    for (std::size_t i = 0; i < 2 * kWaterfallCols; ++i) {
        wide += std::string(i == 0 ? "" : ",") + (i == 3 ? "-10" : "-110");
    }
    std::string rows;
    for (int i = 1; i <= static_cast<int>(kWaterfallRows) + 5; ++i) {
        rows += std::string(i == 1 ? "" : ",") + waterfall_row(i, wide, "");
    }
    const Waterfall big = of(rows);
    CHECK(big.rows == kWaterfallRows && big.cols == kWaterfallCols && big.cells.size() == big.rows * big.cols);
    CHECK(big.sequence == static_cast<long long>(kWaterfallRows) + 5);
    CHECK(big.cells[0] == 0 && big.cells[1] == 255 && big.cells[2] == 0);
}

void the_tuner_says_and_asks_only_what_the_analyzer_takes() {
    const char* const summary = R"({"status":"ok","data":{"enabled":true,"link":"ok","reading":{"tuning":{"frequency_hz":101300000,"sample_rate_hz":2048000,"gain_db":28,"tunable":true,"spans_hz":[1024000,2048000]}}}})";
    const AnalyzerView a = parse_analyzer(summary, "", "", false);
    CHECK(a.tuning.known && a.tuning.tunable && a.tuning.spans_hz.size() == 2);
    CHECK(!parse_analyzer(R"({"status":"ok","data":{"enabled":true,"link":"ok"}})", "", "", false).tuning.known);
    CHECK(tune_step(101300000, 100000) == 101400000);
    CHECK(tune_step(kLowestTuneHz, -1e6) == kLowestTuneHz && tune_step(kHighestTuneHz, 1e6) == kHighestTuneHz);
    CHECK(std::string(dab_block_beside(220352000, true).name) == "11D");
    CHECK(std::string(dab_block_beside(220352000, false).name) == "11B");
    CHECK(std::string(dab_block_beside(100e6, false).name) == "5A" && std::string(dab_block_beside(300e6, true).name) == "13F");
    CHECK(tuning_body(std::nullopt, std::nullopt, std::nullopt).empty());
    CHECK(tuning_body(101400000.0, std::nullopt, 30.0) == R"({"frequency_hz":101400000,"gain_db":30.0})");
}

int main() {
    the_tuner_says_and_asks_only_what_the_analyzer_takes();
    without_the_system_answer_nothing_is_valid();
    what_is_missing_stays_missing();
    the_transmitter_and_its_readings();
    an_arming_is_shown_only_whole();
    history_analyzer_and_notices();
    active_alarms_come_first_and_the_list_has_a_limit();
    fm_says_what_it_has_and_no_more();
    dab_services_carry_their_sub_channels();
    readings_are_marked_and_never_zero();
    settings_in_force_and_what_may_be_typed();
    a_change_is_a_command_and_the_answer_is_read();
    a_new_start_or_generation_asks_for_the_configuration_again();
    texts_and_numbers();
    streaming_stations_show_what_the_server_said();
    the_multiplex_editor_data();
    the_loudness_leveller_of_the_multiplex();
    stream_words_and_meters();
    the_waterfall_is_newest_first_and_of_one_tuning();
    a_waterfall_too_large_is_said_and_a_state_is_named();
    the_words_of_the_server_are_said_in_the_language_of_the_screen();
    the_meters_take_only_the_levels_the_server_said();
    std::printf("%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
