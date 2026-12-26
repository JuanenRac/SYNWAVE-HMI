// =============================================================================
// SYNWAVE - tests/test_clock.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The clock of the screen: no time without a trustworthy source, the zones and the body that changes them.
#include <cstdio>
#include <string>

#include "clock_view.hpp"

using namespace synwave::hmi;

namespace {

int g_failures = 0;

void check(bool good, const char* what) {
    if (!good) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

}  // namespace

int main() {
    // 2026-06-01 10:30:00 UTC, two hours ahead with summer time
    const ClockView good = parse_clock(
        "{\"synced\":true,\"source\":\"internet\",\"utc_ms\":1780309800000,\"zone\":\"Europe/Madrid\",\"zone_chosen\":\"\","
        "\"machine_zone\":\"Europe/Madrid\",\"offset_minutes\":120,\"internet\":true,\"ntp_server\":\"pool.ntp.org\"}",
        5000);
    check(good.valid && good.synced && good.internet, "the answer is read");
    check(clock_words(clock_minute(good, 5000)) == "12:30", "the time of the zone");
    check(clock_words(clock_minute(good, 65000)) == "12:31", "the screen counts on");
    check(clock_minute(good, 5000 + kClockOldMs + 1) == -1, "an old answer gives no time");

    const ClockView lost = parse_clock("{\"synced\":false,\"source\":null,\"utc_ms\":null,\"offset_minutes\":0}", 0);
    check(lost.valid && !lost.synced && clock_minute(lost, 0) == -1, "no time is made up");
    check(!parse_clock("", 0).valid && !parse_clock("{\"code\":\"NOT_FOUND\"}", 0).valid, "a server without a clock");
    // the time of a computer that has not synchronised it is shown, and said to be so
    const ClockView own = parse_clock("{\"synced\":false,\"source\":\"system\",\"utc_ms\":1780309800000,\"offset_minutes\":0,\"internet\":false}", 0);
    check(!own.synced && !own.internet && clock_words(clock_minute(own, 0)) == "10:30", "the time of the computer");
    check(clock_words(-1).empty(), "nothing is written without a time");

    const auto zones = parse_zones("{\"zones\":[\"UTC\",\"Europe/Madrid\",\"Europe/Paris\",\"America/Argentina/Salta\",4]}");
    check(zones.size() == 4, "the zones");
    check(zone_regions(zones).size() == 3, "the regions");
    check(zones_of(zones, "Europe").size() == 2, "the places of a region");
    check(zone_place("America/Argentina/Salta") == "Argentina/Salta" && zone_place("UTC") == "UTC", "the place");
    const std::string body = time_command("id", "me", "", "{\"internet\":false}");
    check(body.find("\"action\":\"time.write\"") != std::string::npos && body.find("\"parameters\":{\"internet\":false}}") != std::string::npos,
          "the body of a change");
    return g_failures == 0 ? 0 : 1;
}
