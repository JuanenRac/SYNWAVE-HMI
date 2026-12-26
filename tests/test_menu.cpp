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
bool reachable(Page page, int purpose, int modes, bool all) {
    for (std::size_t step = 0; step < kPages; ++step) {
        if (on_rail(page)) {
            return true;
        }
        const MenuEntry* entry = entry_of(page);
        if (entry == nullptr || page_offer(page, purpose, modes, all) != Offer::Shown) {
            return false;
        }
        page = entry->parent;
    }
    return false;
}

void every_page_in_every_mode() {
    constexpr int kBoth = kModeFm | kModeDab;
    for (std::size_t i = 0; i < kPages; ++i) {
        const Page page = static_cast<Page>(i);
        CHECK(on_rail(rail_of(page)));
        CHECK(on_rail(page) || entry_of(page) != nullptr);
        for (const int modes : {kModeFm, kModeDab, kBoth}) {
            // as it comes, or with "show all": nothing is lost on a complete equipment
            CHECK(reachable(page, kBoth, modes, false) || reachable(page, kBoth, modes, true));
            CHECK(reachable(page, kBoth, modes, true));
        }
        // a mode that is not known, or nothing switched on: everything
        CHECK(reachable(page, kBoth, -1, false));
        CHECK(reachable(page, kBoth, 0, false));
    }
}

void the_mode_leaves_out_the_other_one() {
    constexpr int kBoth = kModeFm | kModeDab;
    CHECK(page_offer(Page::Dab, kBoth, kModeFm, false) == Offer::Hidden);
    CHECK(page_offer(Page::Fm, kBoth, kModeDab, false) == Offer::Hidden);
    CHECK(page_offer(Page::Rds, kBoth, kModeDab, false) == Offer::Hidden);
    CHECK(page_offer(Page::Fm, kBoth, kBoth, false) == Offer::Shown);
    CHECK(page_offer(Page::Dab, kBoth, kBoth, false) == Offer::Shown);
    CHECK(page_offer(Page::Transmitter, kBoth, kModeDab, false) == Offer::Shown);
}

void the_factory_comes_first() {
    // made for FM only: DAB is not offered even when it says it is on, and "show all" does not switch it on
    CHECK(page_offer(Page::Dab, kModeFm, -1, false) == Offer::Hidden);
    CHECK(page_offer(Page::Dab, kModeFm, kModeDab, false) == Offer::Hidden);
    CHECK(page_offer(Page::Dab, kModeFm, -1, true) == Offer::Unavailable);
    CHECK(page_offer(Page::Fm, kModeDab, -1, true) == Offer::Unavailable);
    CHECK(page_offer(Page::Fm, kModeFm, -1, false) == Offer::Shown);
    // no profile: a complete equipment
    CHECK(FactoryProfile().purpose == (kModeFm | kModeDab) && FactoryProfile().power_model.empty());
    CHECK(page_offer(Page::Dab, 0, -1, false) == Offer::Shown);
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
