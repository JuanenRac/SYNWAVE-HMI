// =============================================================================
// SYNWAVE - tests/test_audio.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Listening over the cable and the points of the audio path, without any port or loudspeaker.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "audio_link.hpp"
#include "audio_sample.hpp"
#include "audio_view.hpp"

using namespace synwave::hmi;

#define CHECK(condition)                                              \
    do {                                                              \
        if (!(condition)) {                                           \
            std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
            std::exit(1);                                             \
        }                                                             \
    } while (false)

namespace {

Frame answer(MessageType type, std::uint32_t id, const std::string& payload) {
    Frame frame;
    frame.type = type;
    frame.command_id = id;
    frame.payload = payload;
    return frame;
}

void test_channel() {
    AudioChannel channel;
    CHECK(!channel.next());
    channel.listen("station:1", "stream", "Bearer abc");
    const auto asked = channel.next();
    CHECK(asked && asked->type == MessageType::AudioListen);
    CHECK(asked->payload == R"({"source":"station:1","point":"stream","authorization":"Bearer abc"})");
    CHECK(!channel.next());
    // "AAAA" are three bytes: an odd number is no sound of 16 bits
    channel.frame(answer(MessageType::AudioData, asked->id, R"({"d":"AAAA"})"));
    CHECK(channel.take().empty() && !channel.state().sounding);
    channel.frame(answer(MessageType::AudioData, asked->id + 1, R"({"d":"AAAAAA=="})"));
    CHECK(channel.take().empty());
    channel.frame(answer(MessageType::AudioData, asked->id, R"({"d":"AAAAAA=="})"));
    CHECK(channel.state().sounding && channel.take().size() == 4);
    channel.frame(answer(MessageType::AudioEnd, asked->id, R"({"reason":"feature_off"})"));
    CHECK(channel.state().source.empty() && channel.state().reason == "feature_off");

    channel.listen("fm:1", "processor_out", "");
    const auto second = channel.next();
    CHECK(second && second->payload == R"({"source":"fm:1","point":"processor_out"})");
    // what waits to be heard is bounded
    const std::string block(4000, 'A');  // 3000 bytes
    for (int i = 0; i < 20; ++i) {
        channel.frame(answer(MessageType::AudioData, second->id, "{\"d\":\"" + block + "\"}"));
    }
    CHECK(channel.take().size() <= kListenHeld);
    channel.listen("", "", "");
    const auto stop = channel.next();
    CHECK(stop && stop->payload == R"({"source":"","point":""})");
    channel.listen("fm:1", "processor_in", "");
    channel.lost();
    CHECK(!channel.next() && channel.state().reason == "link_lost");
}

void test_view() {
    AudioView view = parse_audio(audio_sample::view());
    CHECK(view.loaded && view.listen && view.sources.size() == 2);
    CHECK(view.source("fm:1") != nullptr && view.source("fm:1")->points.size() == 2);
    CHECK(!view.any_simulated());
    apply_audio_meters(audio_sample::meters(), view);
    CHECK(view.metered == "station:1" && view.levels.size() == 3 && view.any_simulated());
    CHECK(view.level("stream")->peak[1] == -7.5F && !view.level("encoder_out")->rms[0]);
    apply_audio_meters("{}", view);
    CHECK(view.metered.empty() && view.levels.empty());
    CHECK(!parse_audio("nonsense").loaded);
    CHECK(audio_point_out("processor_out") && !audio_point_out("stream"));
}

}  // namespace

int main() {
    test_channel();
    test_view();
    std::puts("audio: passed");
    return 0;
}
