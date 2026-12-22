// =============================================================================
// SYNWAVE - core/panel_link.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The display end of the USB link: bytes in, bytes out, and the state to draw. It owns no port and no clock, so that
// it runs on a PC exactly as on the ESP32-P4. Times are milliseconds of a clock that does not wrap (ExtendedClock).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "protocol.hpp"
#include "state_report.hpp"

namespace synwave::hmi {

constexpr std::uint64_t kHeartbeatMs = 1000;
constexpr std::uint64_t kLinkLostMs = 3000;
constexpr std::uint64_t kCommandTimeoutMs = 3000;

// The answer to the last mute. Unconfirmed: no answer arrived, so nothing is assumed and nothing is sent again.
enum class MuteStatus { None, Pending, Accepted, InProgress, Completed, Rejected, Failed, Unconfirmed };

class PanelLink {
public:
    void receive(std::string_view bytes, std::uint64_t now_ms) {
        for (const Frame& frame : reader_.feed(bytes)) {
            drop_if_silent(now_ms);
            heard_ = true;
            last_heard_ms_ = now_ms;
            switch (frame.type) {
                case MessageType::HelloAck:
                    greeted_ = true;
                    peer_version_ = frame.version;
                    break;
                case MessageType::Ping:
                    queue(MessageType::Pong);
                    break;
                case MessageType::State:
                    // A state that cannot be read replaces the old one: the panel must not keep showing it.
                    report_ = parse_state_report(frame.payload);
                    report_at_ms_ = now_ms;
                    break;
                case MessageType::CommandResult:
                    result(frame);
                    break;
                default:
                    break;
            }
        }
    }

    // Call often. Returns the bytes to write to the port.
    std::string tick(std::uint64_t now_ms) {
        drop_if_silent(now_ms);
        if ((mute_ == MuteStatus::Pending || mute_ == MuteStatus::Accepted || mute_ == MuteStatus::InProgress) &&
            now_ms - mute_at_ms_ > kCommandTimeoutMs) {
            mute_ = MuteStatus::Unconfirmed;
        }
        if (!sent_heartbeat_ || now_ms - heartbeat_at_ms_ >= kHeartbeatMs) {
            sent_heartbeat_ = true;
            heartbeat_at_ms_ = now_ms;
            queue(greeted_ ? MessageType::Ping : MessageType::Hello);
        }
        std::string out;
        out.swap(out_);
        return out;
    }

    // One mute order with a new identifier. False, and nothing is queued, without a link (use the physical button).
    bool mute(std::uint64_t now_ms) {
        if (!linked(now_ms)) {
            return false;
        }
        Frame frame = make(MessageType::Command);
        frame.command_id = ++last_command_id_;
        frame.payload = "{\"action\":\"mute\"}";
        out_ += encode_frame(frame);
        mute_ = MuteStatus::Pending;
        mute_at_ms_ = now_ms;
        return true;
    }

    bool linked(std::uint64_t now_ms) const { return heard_ && now_ms - last_heard_ms_ <= kLinkLostMs; }

    EquipmentState led_state(std::uint64_t now_ms) const {
        return linked(now_ms) ? panel_state(report_, now_ms - report_at_ms_) : EquipmentState::Unknown;
    }

    MuteStatus mute_status() const { return mute_; }
    const std::string& mute_reason() const { return mute_reason_; }
    std::uint8_t peer_version() const { return peer_version_; }
    std::uint32_t dropped_frames() const { return reader_.dropped(); }

private:
    Frame make(MessageType type) {
        Frame frame;
        frame.type = type;
        frame.sequence = sequence_++;
        return frame;
    }
    void queue(MessageType type) { out_ += encode_frame(make(type)); }

    void drop_if_silent(std::uint64_t now_ms) {
        if (!heard_ || linked(now_ms)) {
            return;
        }
        heard_ = false;
        greeted_ = false;
        report_.reset();
        out_.clear();  // nothing queued before the loss is sent after it
        if (mute_ == MuteStatus::Pending || mute_ == MuteStatus::Accepted || mute_ == MuteStatus::InProgress) {
            mute_ = MuteStatus::Unconfirmed;
        }
    }

    void result(const Frame& frame) {
        const bool waiting = mute_ == MuteStatus::Pending || mute_ == MuteStatus::Accepted || mute_ == MuteStatus::InProgress;
        if (!waiting || frame.command_id != last_command_id_) {
            return;
        }
        const std::optional<json::Value> doc = json::parse(frame.payload);
        if (!doc) {
            return;
        }
        const std::string_view status = doc->string_at("status");
        if (status == "accepted") {
            mute_ = MuteStatus::Accepted;
        } else if (status == "in_progress") {
            mute_ = MuteStatus::InProgress;
        } else if (status == "completed") {
            mute_ = MuteStatus::Completed;
        } else if (status == "rejected") {
            mute_ = MuteStatus::Rejected;
        } else if (status == "failed") {
            mute_ = MuteStatus::Failed;
        } else {
            return;
        }
        mute_reason_ = doc->string_at("reason");
    }

    FrameReader reader_;
    std::string out_;
    std::optional<StateReport> report_;
    std::string mute_reason_;
    std::uint64_t last_heard_ms_ = 0;
    std::uint64_t report_at_ms_ = 0;
    std::uint64_t heartbeat_at_ms_ = 0;
    std::uint64_t mute_at_ms_ = 0;
    std::uint32_t last_command_id_ = 0;
    std::uint16_t sequence_ = 0;
    std::uint8_t peer_version_ = 0;
    MuteStatus mute_ = MuteStatus::None;
    bool heard_ = false;
    bool greeted_ = false;
    bool sent_heartbeat_ = false;
};

}  // namespace synwave::hmi
