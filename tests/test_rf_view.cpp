// =============================================================================
// SYNWAVE - tests/test_rf_view.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the analyzer screens read of the server (mask and limit, impulse response, constellation, identification,
// limits and parts) and the bodies they send back. The answers are made up (rf_sample.hpp).
#include <cmath>
#include <cstdio>
#include <string>

#include "monitor.hpp"
#include "rf_sample.hpp"
#include "settings.hpp"

using namespace synwave::hmi;

namespace {

int g_failed = 0;

#define CHECK(condition)                                                      \
    do {                                                                      \
        if (!(condition)) {                                                   \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition);        \
            ++g_failed;                                                       \
        }                                                                     \
    } while (false)

void a_dab_report() {
    const AnalyzerView a = parse_analyzer(rf_sample::kRfSummary, "", rf_sample::dab_figures(), true, rf_sample::kRfAlarms);
    CHECK(a.has_reading && a.simulated && a.status == "ok");
    CHECK(a.report.mer_db && std::fabs(*a.report.mer_db - 21.4f) < 0.01f);
    const rf::Mask& mask = a.report.mask;
    CHECK(mask.present && mask.status == "ok" && mask.passed == 1);
    CHECK(mask.level.size() == rf::kCurvePoints && mask.limit.size() == mask.level.size());
    CHECK(std::isnan(mask.limit[mask.limit.size() / 2]));  // inside the block the mask says nothing
    CHECK(mask.limit.front() < -50 && mask.first_hz < -1e6f && mask.last_hz > 1e6f);
    const rf::Impulse& impulse = a.report.impulse;
    CHECK(impulse.present && impulse.level.size() == rf::kCurvePoints && impulse.late.size() == impulse.level.size());
    float strongest = -200;
    float late = -200;
    for (std::size_t i = 0; i < impulse.level.size(); ++i) {
        strongest = std::max(strongest, impulse.level[i]);
        if (impulse.late[i] != 0) {
            late = std::max(late, impulse.level[i]);
        }
    }
    CHECK(strongest == 0 && late == -14);  // the paths survive the cut to fewer points
    CHECK(a.report.constellation.i.size() == rf::kConstellation);
    CHECK(std::abs(std::abs(a.report.constellation.i[0]) - 45) <= 8);
    CHECK(a.report.tii.state == rf::TiiState::Read && a.report.tii.list.size() == 3);
    CHECK(a.report.tii.list[0].id == "12:3" && a.report.tii.list[2].id == "?:5");
}

void the_mask_of_the_alarm_is_drawn() {
    std::string alarms = rf_sample::kRfAlarms;
    alarms.replace(alarms.find("\"mask\":\"other_cases\""), 20, "\"mask\":\"critical_area\"");
    const AnalyzerView a = parse_analyzer(rf_sample::kRfSummary, "", rf_sample::dab_figures(), true, alarms);
    CHECK(a.report.mask.passed == 0);
    CHECK(a.report.mask.margin_db && *a.report.mask.margin_db < 0);
}

void an_fm_report() {
    const AnalyzerView a = parse_analyzer(rf_sample::kRfSummary, "", rf_sample::fm_figures(), false, rf_sample::kRfAlarms);
    CHECK(a.report.mask.present && a.report.mask.passed == 1 && a.report.mask.floor_db == -100);
    CHECK(a.report.mask.level.size() == rf::kCurvePoints);
    CHECK(a.report.mask.limit.front() == -35 && std::isnan(a.report.mask.limit[a.report.mask.limit.size() / 2]));
    CHECK(!a.report.impulse.present && a.report.constellation.i.empty() && a.report.tii.state == rf::TiiState::Absent);
}

void nothing_is_made_up() {
    const AnalyzerView a = parse_analyzer(rf_sample::kRfSummary, "", R"({"status":"ok","data":{"reading":{"dab":{"status":"ok","mask":null,"tii":{"transmitters":null},"constellation":null,"impulse_response":null}}}})", true);
    CHECK(a.simulated);  // nobody said it was received
    CHECK(!a.report.mask.present && !a.report.impulse.present && a.report.constellation.i.empty());
    CHECK(a.report.tii.state == rf::TiiState::TooShort && !a.report.mer_db);
    CHECK(!a.limits.loaded);
    CHECK(!rf::parse_limits("not json").loaded);
    CHECK(!parse_analyzer(R"({"status":"ok","data":{"enabled":false,"link":"off"}})", "", "", true, "").report.mask.present);
}

void the_limits_and_parts() {
    const AnalyzerView a = parse_analyzer(rf_sample::kRfSummary, "", rf_sample::dab_figures(), true, rf_sample::kRfAlarms);
    CHECK(a.limits.loaded && a.limits.checks.size() == rf::kChecks);
    const rf::Check& mer = a.limits.checks[2];
    CHECK(mer.id == "mer" && mer.enabled && mer.min && *mer.min == 15 && !mer.max && mer.value == "21.4" && mer.simulated);
    CHECK(a.limits.checks[7].expected.size() == 2 && a.limits.checks[7].value == "12:3  41:9  ?:5");
    CHECK(a.options.features.size() == 6 && a.options.simulation && a.options.fault == "echo" && a.options.faults.size() == 7);
    CHECK(rf::stepped(mer, true, 1) == 16);
    const rf::Check& pilot = a.limits.checks[5];
    rf::Check near = pilot;
    near.min = 7500;
    CHECK(rf::stepped(near, true, 1) == 7500);   // the lower limit does not pass the upper one
    CHECK(rf::stepped(near, false, -1) == 7500);
    rf::Check echo = a.limits.checks[3];
    echo.max = 0;
    CHECK(rf::stepped(echo, false, 1) == 0);
}

void the_bodies_sent() {
    CHECK(rf::enable_body("mer", false) == R"({"checks":{"mer":{"enabled":false}}})");
    CHECK(rf::number_body("mer", "min_db", 20) == R"({"checks":{"mer":{"min_db":20}}})");
    CHECK(rf::mask_body("critical_area") == R"({"checks":{"dab_mask":{"mask":"critical_area"}}})");
    CHECK(rf::mask_body("x\"}").empty() && rf::enable_body("a\"b", true).empty());
    CHECK(rf::feature_body("dab_tii", false) == R"({"features":{"dab_tii":false}})");
    CHECK(rf::fault_body("echo") == R"({"simulation_fault":"echo"})");
    const AnalyzerView a = parse_analyzer(rf_sample::kRfSummary, "", rf_sample::dab_figures(), true);
    CHECK(rf::expected_body(a.report.tii.list) == R"({"checks":{"tii":{"expected":["12:3","41:9"]}}})");  // an unknown one is left out
    CHECK(rf::expected_body({}).empty());
}

void the_switches() {
    Settings s;
    CHECK(s.analyzer_screens && editing(s, Editing::Analyzer));
    set_editing(s, Editing::Analyzer, false);
    CHECK(!s.edit_analyzer && s.analyzer_screens);
}

}  // namespace

int main() {
    a_dab_report();
    the_mask_of_the_alarm_is_drawn();
    an_fm_report();
    nothing_is_made_up();
    the_limits_and_parts();
    the_bodies_sent();
    the_switches();
    std::printf(g_failed == 0 ? "rf view: all passed\n" : "rf view: %d failed\n", g_failed);
    return g_failed == 0 ? 0 : 1;
}
