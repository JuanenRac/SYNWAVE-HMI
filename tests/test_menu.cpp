// =============================================================================
// SYNWAVE - tests/test_menu.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The menu (core/menu.hpp): every page can be reached in every mode, the factory profile is not undone by "show all",
// and the mode travels in the STATE message and comes out of the list of outputs.
#include <cstdio>

#include "menu.hpp"
#include "outputs.hpp"
#include "readings_view.hpp"
#include "simulated.hpp"
#include "state_report.hpp"

using namespace synwave::hmi;

namespace {

int failures = 0;

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                        \
        }                                                                      \
    } while (false)

// A page is reachable when every step from a group on the left down to it is offered.
bool reachable(Page page, const FactoryProfile* made, int modes, bool all) {
    for (std::size_t step = 0; step < kPages; ++step) {
        if (on_rail(page)) {
            return true;
        }
        const MenuEntry* entry = entry_of(page);
        if (entry == nullptr || page_offer(page, made, modes, all) != Offer::Shown) {
            return false;
        }
        page = entry->parent;
    }
    return false;
}

void every_page_in_every_mode() {
    for (std::size_t i = 0; i < kPages; ++i) {
        const Page page = static_cast<Page>(i);
        CHECK(on_rail(rail_of(page)));
        CHECK(on_rail(page) || entry_of(page) != nullptr);
        for (const int modes : {kModeFm, kModeDab, kModeFm | kModeDab}) {
            // as it comes, or with "show all": nothing is lost on a complete equipment
            CHECK(reachable(page, nullptr, modes, false) || reachable(page, nullptr, modes, true));
            CHECK(reachable(page, nullptr, modes, true));
        }
        // a mode that is not known, or nothing switched on: everything
        CHECK(reachable(page, nullptr, -1, false));
        CHECK(reachable(page, nullptr, 0, false));
    }
}

void the_mode_leaves_out_the_other_one() {
    CHECK(page_offer(Page::Dab, nullptr, kModeFm, false) == Offer::Hidden);
    CHECK(page_offer(Page::Fm, nullptr, kModeDab, false) == Offer::Hidden);
    CHECK(page_offer(Page::Rds, nullptr, kModeDab, false) == Offer::Hidden);
    CHECK(page_offer(Page::Fm, nullptr, kModeFm | kModeDab, false) == Offer::Shown);
    CHECK(page_offer(Page::Transmitter, nullptr, kModeDab, false) == Offer::Shown);
}

void the_factory_comes_first() {
    // the answer of the server, made up, for a unit made for FM only
    const auto made = parse_equipment(
        R"({"status":"ok","data":{"source":"factory","purpose":"FM","dac_module":"ECO","power_model":{"id":"LAB-300","pa_modules":2,"max_fm_w":300,"max_dab_w":null},)"
        R"("features":{"fm":true,"rds":true,"dab":false,"dab_multiplex":false,"dab_streaming":false,"eti_edi":false,"fm_and_dab":false},)"
        R"("outputs":{"fm":1,"dab":0},"setting_groups":["fm","rds","audio","reference","system"]}})");
    CHECK(made != nullptr && made->purpose == "FM" && made->power_model.id == "LAB-300" && !made->power_model.max_dab_w);
    CHECK(made->setting_groups.size() == 5 && !made->features.dab && made->features.rds);
    // DAB is not offered even when it says it is on, and "show all" does not switch it on
    CHECK(page_offer(Page::Dab, made.get(), -1, false) == Offer::Hidden);
    CHECK(page_offer(Page::Dab, made.get(), kModeDab, false) == Offer::Hidden);
    CHECK(page_offer(Page::Dab, made.get(), -1, true) == Offer::Unavailable);
    CHECK(page_offer(Page::Fm, made.get(), -1, false) == Offer::Shown);
    // a server without the route, or an answer that is not understood: everything
    CHECK(parse_equipment("") == nullptr);
    CHECK(parse_equipment(R"({"status":"error","error":{"code":"NOT_FOUND"}})") == nullptr);
    CHECK(parse_equipment(R"({"status":"ok","data":{}})") == nullptr);
    CHECK(page_offer(Page::Dab, nullptr, -1, false) == Offer::Shown);
    // the same object over the USB link
    StateReport report;
    report.equipment = made;
    const auto read = parse_state_report(to_json(report));
    CHECK(read && read->equipment != nullptr && to_json(*read->equipment) == to_json(*made));
    CHECK(to_json(StateReport()).find("equipment") == std::string::npos);
}

void alarms_lead_to_their_page() {
    CHECK(alarm_page("DAB_INPUT_LOST", "server") == Page::Dab);
    CHECK(alarm_page("RDS_ENCODER", "server") == Page::Rds);
    CHECK(alarm_page("OVERDEVIATION", "fm") == Page::Fm);
    CHECK(alarm_page("VSWR_HIGH", "pa") == Page::Power);
    CHECK(alarm_page("RF_MUTE_UNCONFIRMED", "server") == Page::Transmitter);
    CHECK(!alarm_page("SENSOR_FAULT", "simulator"));
}

void the_mode_in_the_state_message() {
    StateReport report;
    CHECK(to_json(report).find("fm_on") == std::string::npos);
    report.modes = kModeDab;
    CHECK(parse_state_report(to_json(report))->modes == kModeDab);
    report.modes = 0;
    CHECK(parse_state_report(to_json(report))->modes == 0);
    // a sender that does not say it, or says half of it
    CHECK(parse_state_report(R"({"state":"TX_ACTIVE","rf":"ACTIVE","alarm":"NONE","age_ms":0})")->modes == -1);
    CHECK(parse_state_report(R"({"state":"TX_ACTIVE","rf":"ACTIVE","alarm":"NONE","age_ms":0,"fm_on":true})")->modes == -1);
}

void the_mode_from_the_outputs() {
    CHECK(modes_of(parse_outputs("")) == -1);
    CHECK(modes_of(parse_outputs(
              R"({"status":"ok","data":{"fm":[{"channel":1,"enabled":true}],"dab":[{"channel":1,"enabled":false}]}})")) == kModeFm);
    CHECK(modes_of(parse_outputs(
              R"({"status":"ok","data":{"fm":[{"channel":1,"enabled":true}],"dab":[{"channel":1,"enabled":true}]}})")) ==
          (kModeFm | kModeDab));
    CHECK(modes_of(parse_outputs(R"({"status":"ok","data":{"fm":[{"channel":1,"enabled":false}]}})")) == 0);
}

// One notice for the whole screen: any simulated answer lights it, and no reading carries its own.
void simulated_data_is_said_once() {
    Details detail;
    const PowerView power;
    const HistoryView history;
    const AnalyzerView analyzer;  // says simulated until something is read
    const EwsView ews;
    const PreflightView preflight;
    const auto said = [&](const PowerView& p) { return data_simulated(detail, p, history, analyzer, ews, preflight, nullptr); };
    CHECK(!said(power));
    detail.valid = true;
    Reading reading;
    reading.id = "pa.vswr";
    reading.value = "1.2";
    reading.quality = "VALID";
    reading.hardware = true;
    detail.readings.push_back(reading);
    CHECK(!said(power));
    detail.simulated = true;
    CHECK(said(power));
    detail.simulated = false;
    detail.readings.front().hardware = false;
    CHECK(said(power));
    CHECK(reading_note(detail.readings.front(), 0).empty());
    CHECK(tile_of(detail, "pa.vswr", 0).note.empty());
    detail.readings.clear();
    PowerView simulated_power;
    simulated_power.valid = true;
    simulated_power.simulated = true;
    CHECK(said(simulated_power));
}

}  // namespace

int main() {
    every_page_in_every_mode();
    the_mode_leaves_out_the_other_one();
    the_factory_comes_first();
    alarms_lead_to_their_page();
    the_mode_in_the_state_message();
    the_mode_from_the_outputs();
    simulated_data_is_said_once();
    return failures == 0 ? 0 : 1;
}
