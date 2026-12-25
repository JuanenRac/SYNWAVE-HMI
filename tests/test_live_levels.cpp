// =============================================================================
// SYNWAVE - tests/test_live_levels.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "live_levels.hpp"

using namespace synwave::hmi::live;

static int failures = 0;
#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                \
        }                                                              \
    } while (0)

int main() {
    const std::string stream =
        "retry: 2000\nevent: hello\ndata: {\"rate_hz\":20}\n\n"
        "event: levels\r\ndata: {\"seq\":1,\"meters\":[{\"id\":\"station:3\",\"simulated\":false,\"peak_dbfs\":[-6.5,null],"
        "\"rms_dbfs\":[-18,-19],\"clip\":[false,true]},{\"id\":\"fm:1:audio\",\"simulated\":true,\"peak_dbfs\":null}]}\r\n\r\n";
    // in pieces of every size, the same events come out
    for (std::size_t piece : {std::size_t(1), std::size_t(7), stream.size()}) {
        SseReader reader;
        std::vector<std::pair<std::string, std::string>> events;
        for (std::size_t at = 0; at < stream.size(); at += piece) {
            reader.feed(std::string_view(stream).substr(at, piece),
                        [&events](std::string_view e, std::string_view d) { events.emplace_back(e, d); });
        }
        CHECK(events.size() == 2 && events[0].first == "hello" && events[1].first == "levels");
        const auto meters = parse_frame(events[1].second);
        CHECK(meters && meters->size() == 2);
        if (meters && meters->size() == 2) {
            const Meter& one = (*meters)[0];
            CHECK(one.id == "station:3" && !one.simulated && one.peak[0] == -6.5f && !one.peak[1] && one.rms[1] == -19.0f);
            CHECK(!one.clip[0] && one.clip[1]);
            CHECK((*meters)[1].simulated && !(*meters)[1].peak[0]);
        }
    }
    CHECK(!parse_frame("{}") && !parse_frame("not json"));
    // a line too long spoils its event and only that one
    SseReader reader;
    int seen = 0;
    const auto count = [&seen](std::string_view, std::string_view) { ++seen; };
    reader.feed("data: " + std::string(kMaxEvent + 10, 'x') + "\n\n", count);
    CHECK(seen == 0);
    reader.feed("data: {}\n\n", count);
    CHECK(seen == 1);
    // a stale stream shows nothing
    Store store;
    CHECK(store.find("station:3", 10) == nullptr);
    store.meters = {Meter{"station:3", {}, {}, {false, false}, false}};
    store.at_ms = 1000;
    CHECK(store.find("station:3", 1000 + kStaleMs) != nullptr);
    CHECK(store.find("station:3", 1001 + kStaleMs) == nullptr && store.find("station:4", 1000) == nullptr);
    return failures == 0 ? 0 : 1;
}
