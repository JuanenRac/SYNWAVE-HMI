// =============================================================================
// SYNWAVE - core/panel_link.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The display end of the USB link: bytes in, bytes out, and the state to draw. It owns no port and no clock, so that
// it runs on a PC exactly as on the ESP32-P4. Times are milliseconds of a clock that does not wrap (ExtendedClock).
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "lists.hpp"
#include "panel_settings.hpp"
#include "protocol.hpp"
#include "state_report.hpp"
#include "usb_api.hpp"

namespace synwave::hmi {

constexpr std::uint64_t kHeartbeatMs = 1000;
constexpr std::uint64_t kLinkLostMs = 3000;
constexpr std::uint64_t kCommandTimeoutMs = 3000;
constexpr std::uint64_t kPageTimeoutMs = 2000;
constexpr std::uint64_t kPageRefreshMs = 5000;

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
                    if (other_) {
                        other_(frame, now_ms);
                    }
                    greeted_ = true;
                    peer_version_ = frame.version;
                    if (api_ != nullptr) {
                        api_->offer(offer_of(frame));
                    }
                    if (wanted_ != ListKind::None) {
                        ask_page(now_ms, true);  // the other end has forgotten what was open
                    }
                    break;
                case MessageType::Page:
                    page(frame.payload);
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
                case MessageType::Config:
                    config(frame.payload);
                    break;
                case MessageType::ApiResponse:
                    if (api_ != nullptr) {
                        api_->response(frame.command_id, frame.payload, now_ms);
                    }
                    break;
                case MessageType::Live:
                    if (api_ != nullptr) {
                        api_->live(frame.command_id, frame.payload);
                    }
                    break;
                default:
                    // the messages of the paired phones go to whoever carries them
                    if (other_) {
                        other_(frame, now_ms);
                    }
                    break;
            }
        }
    }

    // Where the greeting of the computer and the messages this class does not know go.
    void on_other(std::function<void(const Frame&, std::uint64_t)> other) { other_ = std::move(other); }

    // The bytes of one more message of this end, with its own place in the count.
    std::string encoded(MessageType type, std::uint32_t command_id, std::string payload) {
        Frame frame = make(type);
        frame.command_id = command_id;
        frame.payload = std::move(payload);
        return encode_frame(frame);
    }

    // Call often. Returns the bytes to write to the port.
    std::string tick(std::uint64_t now_ms) {
        drop_if_silent(now_ms);
        if ((mute_ == MuteStatus::Pending || mute_ == MuteStatus::Accepted || mute_ == MuteStatus::InProgress) &&
            now_ms - mute_at_ms_ > kCommandTimeoutMs) {
            mute_ = MuteStatus::Unconfirmed;
        }
        if (list_state_ == ListState::Waiting && now_ms - asked_at_ms_ > kPageTimeoutMs) {
            list_state_ = ListState::Unavailable;
        }
        // an open list is read again, so that what it shows does not grow old
        if (wanted_ != ListKind::None && greeted_ && now_ms - asked_at_ms_ >= kPageRefreshMs) {
            ask_page(now_ms, false);
        }
        if (!sent_heartbeat_ || now_ms - heartbeat_at_ms_ >= kHeartbeatMs) {
            sent_heartbeat_ = true;
            heartbeat_at_ms_ = now_ms;
            queue(greeted_ ? MessageType::Ping : MessageType::Hello);
            // what the front LEDs are doing, only when the equipment asked for it
            if (greeted_ && settings_ && settings_->led_report) {
                LedReport leds = leds_;
                leds.state = led_state_key(led_state(now_ms));
                send(MessageType::LedState, led_state_json(leds));
            }
        }
        if (api_ != nullptr && greeted_) {
            for (usb::Outgoing& item : api_->drain()) {
                Frame frame = make(item.type);
                frame.command_id = item.id;
                frame.payload = std::move(item.payload);
                out_ += encode_frame(frame);
            }
        }
        std::string out;
        out.swap(out_);
        return out;
    }

    // Where the requests of the pages and their answers go; it must live as long as this object.
    void set_api(usb::Channel* api) { api_ = api; }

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

    // Says which list the open page shows, and from which row. ListKind::None closes it.
    void open_list(ListKind kind, std::size_t offset, std::uint64_t now_ms) {
        const bool view_changed = kind != wanted_;
        wanted_ = kind;
        offset_ = offset;
        rows_ = ListPage();
        if (kind == ListKind::None) {
            list_state_ = ListState::Idle;
            if (view_changed && linked(now_ms)) {
                send(MessageType::View, view_json(kind));
            }
            return;
        }
        if (!linked(now_ms)) {
            list_state_ = ListState::Unavailable;
            asked_at_ms_ = now_ms;
            return;
        }
        list_state_ = ListState::Waiting;
        ask_page(now_ms, view_changed);
    }
    ListState list_state() const { return list_state_; }
    const ListPage& list() const { return rows_; }

    // Whether the last state said that the equipment was ever set up: -1 not said or no link.
    int commissioned(std::uint64_t now_ms) const { return linked(now_ms) && report_ ? report_->commissioned : -1; }
    int modes(std::uint64_t now_ms) const { return linked(now_ms) && report_ ? report_->modes : -1; }
    std::shared_ptr<const FactoryProfile> equipment(std::uint64_t now_ms) const {
        return linked(now_ms) && report_ ? report_->equipment : nullptr;
    }
    bool linked(std::uint64_t now_ms) const { return heard_ && now_ms - last_heard_ms_ <= kLinkLostMs; }

    EquipmentState led_state(std::uint64_t now_ms) const {
        return linked(now_ms) ? panel_state(report_, now_ms - report_at_ms_) : EquipmentState::Unknown;
    }

    // The settings the equipment gave with CONFIG; nothing until it does. They are kept when the link is lost, so that
    // LEDs that were turned off stay off, and replaced by the next CONFIG.
    const std::optional<PanelSettings>& settings() const { return settings_; }
    // What the strip driver is showing (led_report_of). Without a driver it is left as it starts: nothing lit.
    void set_leds(const LedReport& leds) { leds_ = leds; }

    MuteStatus mute_status() const { return mute_; }
    const std::string& mute_reason() const { return mute_reason_; }
    std::uint8_t peer_version() const { return peer_version_; }
    std::uint32_t dropped_frames() const { return reader_.dropped(); }

private:
    static usb::Offer offer_of(const Frame& frame) {
        usb::Offer offer;
        const std::optional<json::Value> doc = json::parse(frame.payload);
        const auto on = [&doc](const char* key) {
            const json::Value* value = doc ? doc->find(key) : nullptr;
            return value != nullptr && value->kind == json::Value::Kind::Number && value->number == 1;
        };
        if (frame.version == kProtocolVersion) {
            offer.api = on("api");
            offer.token = on("token");
            offer.live = on("live");
            offer.audio = on("audio");
        }
        return offer;
    }
    Frame make(MessageType type) {
        Frame frame;
        frame.type = type;
        frame.sequence = sequence_++;
        return frame;
    }
    void queue(MessageType type) { out_ += encode_frame(make(type)); }
    void send(MessageType type, std::string payload) {
        Frame frame = make(type);
        frame.payload = std::move(payload);
        out_ += encode_frame(frame);
    }
    void ask_page(std::uint64_t now_ms, bool with_view) {
        asked_at_ms_ = now_ms;
        if (with_view) {
            send(MessageType::View, view_json(wanted_));
        }
        send(MessageType::PageRequest, page_request_json(wanted_, offset_, kScreenRows));
    }
    void config(const std::string& payload) {
        const std::optional<PanelSettings> got = parse_config(payload);
        std::uint32_t crc = 0;
        if (got) {
            settings_ = got;
            crc = settings_crc(*got);
        }
        send(MessageType::Config, "{\"version\":" + std::to_string(kConfigVersion) + ",\"crc\":" + std::to_string(crc) +
                                      ",\"applied\":" + (got ? "true}" : "false}"));
    }
    void page(const std::string& payload) {
        std::optional<ListPage> got = page_from_json(payload);
        const std::optional<json::Value> doc = json::parse(payload);
        // only the list and the row asked for: a late answer of another page is dropped
        if (!doc || list_of(doc->string_at("list")) != wanted_ || (got && got->offset != offset_)) {
            return;
        }
        if (!got) {
            list_state_ = ListState::Unavailable;
            rows_ = ListPage();
            return;
        }
        rows_ = std::move(*got);
        list_state_ = ListState::Ready;
    }

    void drop_if_silent(std::uint64_t now_ms) {
        if (!heard_ || linked(now_ms)) {
            return;
        }
        heard_ = false;
        greeted_ = false;
        report_.reset();
        rows_ = ListPage();  // old rows are not left looking good
        if (wanted_ != ListKind::None) {
            list_state_ = ListState::Unavailable;
        }
        out_.clear();  // nothing queued before the loss is sent after it
        if (api_ != nullptr) {
            api_->lost();
        }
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

    usb::Channel* api_ = nullptr;
    FrameReader reader_;
    std::function<void(const Frame&, std::uint64_t)> other_;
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
    ListPage rows_;
    std::optional<PanelSettings> settings_;
    LedReport leds_;
    ListState list_state_ = ListState::Idle;
    ListKind wanted_ = ListKind::None;
    std::size_t offset_ = 0;
    std::uint64_t asked_at_ms_ = 0;
    bool heard_ = false;
    bool greeted_ = false;
    bool sent_heartbeat_ = false;
};

}  // namespace synwave::hmi
