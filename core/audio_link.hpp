// =============================================================================
// SYNWAVE - core/audio_link.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Listening over the USB link (docs/USB_PROTOCOL.md, messages 45 to 47): the screen names one point of the audio path,
// the computer sends its sound (16 kHz, one channel, 16 bit) and the server decides whether it may be heard. One point at
// a time. The task of the port fills it and the task of the loudspeaker empties it, so it is locked inside. It owns no
// port and no loudspeaker.
#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "json.hpp"
#include "phone_link.hpp"
#include "protocol.hpp"

namespace synwave::hmi {

constexpr int kListenRate = 16000;
constexpr std::size_t kListenBytesPerSecond = kListenRate * 2;
constexpr std::size_t kListenHeld = kListenBytesPerSecond / 2;  // at most half a second waits to be heard

struct ListenState {
    std::string source, point;  // empty: nothing is asked for
    bool sounding = false;      // sound has arrived
    std::string reason;         // why it ended
};

struct ListenFrame {
    MessageType type;
    std::uint32_t id = 0;
    std::string payload;
};

class AudioChannel {
public:
    // Asks for a point; an empty source stops. `bearer` is that of the person signed in, or empty.
    void listen(const std::string& source, const std::string& point, const std::string& bearer) {
        const std::lock_guard<std::mutex> lock(lock_);
        state_ = ListenState();
        state_.source = source;
        state_.point = source.empty() ? std::string() : point;
        held_.clear();
        ++id_;
        std::string payload = "{\"source\":" + json::quote(source) + ",\"point\":" + json::quote(state_.point);
        if (!bearer.empty()) {
            payload += ",\"authorization\":" + json::quote(bearer);
        }
        waiting_ = ListenFrame{MessageType::AudioListen, id_, payload + "}"};
    }

    // AUDIO_DATA or AUDIO_END of the point asked for; anything else is dropped.
    void frame(const Frame& frame) {
        const std::lock_guard<std::mutex> lock(lock_);
        if (frame.command_id != id_ || state_.source.empty()) {
            return;
        }
        const auto doc = json::parse(frame.payload);
        if (!doc) {
            return;
        }
        if (frame.type == MessageType::AudioEnd) {
            const std::string reason(doc->string_at("reason").substr(0, 40));
            state_ = ListenState();
            state_.reason = reason;
            held_.clear();
            return;
        }
        const std::optional<std::string> sound = from_base64(doc->string_at("d"));
        if (frame.type != MessageType::AudioData || !sound || sound->size() % 2 != 0) {
            return;
        }
        state_.sounding = true;
        // what is too old to be of use is dropped
        if (held_.size() + sound->size() > kListenHeld) {
            held_.clear();
        }
        held_ += *sound;
    }

    // The link is gone: nothing sounds.
    void lost() {
        const std::lock_guard<std::mutex> lock(lock_);
        if (!state_.source.empty()) {
            state_ = ListenState();
            state_.reason = "link_lost";
        }
        held_.clear();
        waiting_.reset();
    }

    // The request waiting to be written.
    std::optional<ListenFrame> next() {
        const std::lock_guard<std::mutex> lock(lock_);
        std::optional<ListenFrame> out;
        out.swap(waiting_);
        return out;
    }

    // The sound that arrived since the last call.
    std::string take() {
        const std::lock_guard<std::mutex> lock(lock_);
        std::string out;
        out.swap(held_);
        return out;
    }

    ListenState state() const {
        const std::lock_guard<std::mutex> lock(lock_);
        return state_;
    }

private:
    mutable std::mutex lock_;
    ListenState state_;
    std::optional<ListenFrame> waiting_;
    std::string held_;
    std::uint32_t id_ = 0;
};

}  // namespace synwave::hmi
