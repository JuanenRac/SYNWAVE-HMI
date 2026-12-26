// =============================================================================
// SYNWAVE - core/link/link_service.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The compute-module end of the USB link (synwave-hmi-link): bytes in, bytes out. It reports the state it is given,
// and passes a mute straight to the supervisor, never through the server.
#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "lists.hpp"
#include "panel_link.hpp"
#include "protocol.hpp"
#include "state_report.hpp"

namespace synwave::hmi {

class StateSource {
public:
    virtual ~StateSource() = default;
    // The last state known, with age_ms counted up to now. Must not block.
    virtual StateReport latest(std::uint64_t now_ms) = 0;
};

// The lists of the server. Neither call blocks.
class ListSource {
public:
    virtual ~ListSource() = default;
    // Which list the screen shows now; ListKind::None: none, nothing more is read.
    virtual void want(ListKind kind) = 0;
    // The answer of the server for that list, when it is a fresh one.
    virtual std::optional<std::string> body(ListKind kind, std::uint64_t now_ms) = 0;
};

// How long a PAGE_REQ waits for the answer of the server before it is told there is none.
constexpr std::uint64_t kPageWaitMs = 1500;

struct MuteOutcome {
    std::string status;  // accepted, in_progress, completed, rejected or failed; empty: nothing is known
    std::string reason;
};

class Supervisor {
public:
    virtual ~Supervisor() = default;
    virtual MuteOutcome mute() = 0;
};

// Without a configured supervisor a mute is answered as failed, never as done.
class NoSupervisor final : public Supervisor {
public:
    MuteOutcome mute() override { return {"failed", "no supervisor connected: use the physical button"}; }
};

constexpr std::size_t kCommandsKept = 64;
// A display that does not answer CONFIG (an older one drops it) is not asked for ever.
constexpr int kSettingsTries = 5;

class LinkService {
public:
    LinkService(StateSource& source, Supervisor& supervisor, ListSource* lists = nullptr)
        : source_(source), supervisor_(supervisor), lists_(lists) {}

    // The settings to give the display (CONFIG) after its greeting; without them nothing is sent.
    void give_settings(const PanelSettings& settings) { settings_ = settings; }
    // The display answered that it applied the settings given now.
    bool settings_applied() const { return applied_; }
    // The display refused them (it changed nothing).
    bool settings_refused() const { return refused_; }
    // The last LED_STATE, with the time it arrived; nothing from a display that is not asked for it.
    const std::optional<LedReport>& leds() const { return leds_; }

    // Returns the bytes to write to the port in answer.
    std::string receive(std::string_view bytes, std::uint64_t now_ms) {
        std::string out;
        for (const Frame& frame : reader_.feed(bytes)) {
            heard_ = true;
            last_heard_ms_ = now_ms;
            switch (frame.type) {
                case MessageType::Hello:
                    // A new session: results of the previous one are not given again.
                    results_.clear();
                    mute_requested_ = false;
                    close_view();
                    out += encode(MessageType::HelloAck, 0, "{\"protocol\":1}");
                    out += state_frame(now_ms);
                    forget_display();
                    out += settings_frame(now_ms);
                    break;
                case MessageType::Config: {
                    const auto doc = json::parse(frame.payload);
                    if (doc && settings_) {
                        const auto crc = detail::whole(&*doc, "crc", 0, 0xFFFFFFFFu);
                        const auto done = detail::truth(&*doc, "applied");
                        applied_ = done && *done && crc && *crc == settings_crc(*settings_);
                        refused_ = done && !*done;
                    }
                    break;
                }
                case MessageType::LedState:
                    if (const std::optional<LedReport> got = parse_led_state(frame.payload)) {
                        leds_ = got;
                    }
                    break;
                case MessageType::Ping:
                    out += encode(MessageType::Pong, 0, {});
                    break;
                case MessageType::View: {
                    const auto doc = json::parse(frame.payload);
                    want(doc ? list_of(doc->string_at("view")) : ListKind::None);
                    break;
                }
                case MessageType::PageRequest:
                    // answered from tick(); a later request takes the place of one still waiting
                    if (const std::optional<PageRequest> request = parse_page_request(frame.payload)) {
                        pending_ = *request;
                        pending_at_ms_ = now_ms;
                        want(request->kind);
                        out += answer_page(now_ms);
                    }
                    break;
                case MessageType::Command: {
                    // No result when nothing is known: the display then keeps the order as unconfirmed.
                    std::string result = command(frame);
                    if (!result.empty()) {
                        out += encode(MessageType::CommandResult, frame.command_id, std::move(result));
                    }
                    break;
                }
                default:
                    break;
            }
        }
        return out;
    }

    // Call often: the state goes out on change and every second, with a heartbeat.
    std::string tick(std::uint64_t now_ms) {
        std::string out = answer_page(now_ms);
        const StateReport report = current(now_ms);
        const std::string key = report.state + '|' + report.rf + '|' + report.alarm + (report.mute_requested ? "|m" : "|");
        if (!sent_ || key != last_key_ || now_ms - state_at_ms_ >= kHeartbeatMs) {
            out += state_frame(now_ms);
        }
        if (!sent_ping_ || now_ms - ping_at_ms_ >= kHeartbeatMs) {
            sent_ping_ = true;
            ping_at_ms_ = now_ms;
            out += encode(MessageType::Ping, 0, {});
        }
        // not answered yet: the service may have started again while the display kept its session
        if (heard_ && !applied_ && !refused_ && settings_tries_ < kSettingsTries && now_ms - settings_at_ms_ >= kHeartbeatMs) {
            out += settings_frame(now_ms);
        }
        return out;
    }

    // Starts again after the port was closed and opened.
    void reset(std::uint64_t now_ms) {
        reader_.reset();
        results_.clear();
        heard_ = false;
        sent_ = false;
        sent_ping_ = false;
        mute_requested_ = false;
        close_view();
        forget_display();
        last_heard_ms_ = now_ms;
    }

    bool linked(std::uint64_t now_ms) const { return heard_ && now_ms - last_heard_ms_ <= kLinkLostMs; }
    // True when nothing was received for 3 s since the last frame or the last reset: the port should be opened again.
    bool silent(std::uint64_t now_ms) const { return now_ms - last_heard_ms_ > kLinkLostMs; }
    std::uint32_t dropped_frames() const { return reader_.dropped(); }

private:
    std::string encode(MessageType type, std::uint32_t command_id, std::string payload) {
        Frame frame;
        frame.type = type;
        frame.sequence = sequence_++;
        frame.command_id = command_id;
        frame.payload = std::move(payload);
        return encode_frame(frame);
    }

    StateReport current(std::uint64_t now_ms) {
        StateReport report = source_.latest(now_ms);
        if (report.state != "TX_ACTIVE" && report.state != "ARMED_MUTED" && report.state != "UNKNOWN") {
            mute_requested_ = false;  // out of service
        }
        report.mute_requested = mute_requested_;
        return report;
    }

    std::string state_frame(std::uint64_t now_ms) {
        const StateReport report = current(now_ms);
        last_key_ = report.state + '|' + report.rf + '|' + report.alarm + (report.mute_requested ? "|m" : "|");
        state_at_ms_ = now_ms;
        sent_ = true;
        return encode(MessageType::State, 0, to_json(report));
    }

    void forget_display() {
        applied_ = false;
        refused_ = false;
        settings_tries_ = 0;
        leds_.reset();
    }

    std::string settings_frame(std::uint64_t now_ms) {
        if (!settings_) {
            return {};
        }
        settings_at_ms_ = now_ms;
        ++settings_tries_;
        return encode(MessageType::Config, 0, config_json(*settings_));
    }

    void want(ListKind kind) {
        if (lists_ != nullptr) {
            lists_->want(kind);
        }
    }

    void close_view() {
        pending_.reset();
        want(ListKind::None);
    }

    std::string answer_page(std::uint64_t now_ms) {
        if (!pending_) {
            return {};
        }
        std::optional<ListPage> page;
        if (lists_ != nullptr) {
            if (const std::optional<std::string> body = lists_->body(pending_->kind, now_ms)) {
                page = page_from_server(pending_->kind, *body, pending_->offset, pending_->limit);
            }
            if (!page && now_ms - pending_at_ms_ < kPageWaitMs) {
                return {};
            }
        }
        std::string payload = page ? to_json(*page) : page_error_json(pending_->kind);
        // a page that would not fit in a frame is sent shorter; the total stays
        while (page && payload.size() > kMaxPayload && !page->rows.empty()) {
            page->rows.pop_back();
            payload = to_json(*page);
        }
        pending_.reset();
        return encode(MessageType::Page, 0, std::move(payload));
    }

    static std::string answer(std::string_view status, std::string_view reason) {
        return "{\"status\":" + json::quote(status) + ",\"reason\":" + json::quote(reason) + "}";
    }

    std::string command(const Frame& frame) {
        if (frame.command_id == 0) {
            return answer("rejected", "a command needs an identifier");
        }
        for (const auto& known : results_) {
            if (known.first == frame.command_id) {
                return known.second;  // a repeat gets the same result and nothing happens again
            }
        }
        const auto doc = json::parse(frame.payload);
        std::string result;
        if (!doc || doc->string_at("action") != "mute") {
            result = answer("rejected", frame.version == kProtocolVersion ? "action not available" : "different protocol version: only mute");
        } else {
            const MuteOutcome outcome = supervisor_.mute();
            const std::string_view status = outcome.status;
            if (status == "accepted" || status == "in_progress" || status == "completed") {
                mute_requested_ = true;
            }
            result = status.empty() ? std::string() : answer(outcome.status, outcome.reason);
        }
        results_.emplace_back(frame.command_id, result);
        if (results_.size() > kCommandsKept) {
            results_.pop_front();
        }
        return result;
    }

    StateSource& source_;
    Supervisor& supervisor_;
    ListSource* lists_;
    std::optional<PageRequest> pending_;
    std::uint64_t pending_at_ms_ = 0;
    FrameReader reader_;
    std::deque<std::pair<std::uint32_t, std::string>> results_;
    std::string last_key_;
    std::uint64_t last_heard_ms_ = 0;
    std::uint64_t state_at_ms_ = 0;
    std::uint64_t ping_at_ms_ = 0;
    std::uint16_t sequence_ = 0;
    bool heard_ = false;
    bool sent_ = false;
    bool sent_ping_ = false;
    bool mute_requested_ = false;
    std::optional<PanelSettings> settings_;
    std::optional<LedReport> leds_;
    std::uint64_t settings_at_ms_ = 0;
    int settings_tries_ = 0;
    bool applied_ = false;
    bool refused_ = false;
};

}  // namespace synwave::hmi
