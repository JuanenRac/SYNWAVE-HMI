// =============================================================================
// SYNWAVE - core/link/supervisor_link.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Interface between synwave-hmi-link and the supervisor of the equipment (proposal, docs/SUPERVISOR_INTERFACE.md):
// one request line and one answer line for each order. The only order is the mute; nothing here can unmute.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "json.hpp"
#include "link_service.hpp"

namespace synwave::hmi {

constexpr std::size_t kSupervisorLineMax = 512;
constexpr std::size_t kSupervisorReasonMax = 120;
constexpr std::string_view kSupervisorMuteRequest = "{\"v\":1,\"action\":\"mute\"}\n";

enum class Delivery {
    NotSent,   // the supervisor did not get the whole request
    NoAnswer,  // it got it and no answer line arrived in time
    Answered,
};

struct Exchange {
    Delivery delivery = Delivery::NotSent;
    std::string reply;  // one line, only when answered
};

class SupervisorChannel {
public:
    virtual ~SupervisorChannel() = default;
    // Sends one request line and waits, for a bounded time, for one answer line.
    virtual Exchange exchange(std::string_view request) = 0;
};

// nullopt unless the line is a version 1 answer with a known status.
inline std::optional<MuteOutcome> parse_supervisor_reply(std::string_view line) {
    if (line.size() > kSupervisorLineMax) {
        return std::nullopt;
    }
    const std::optional<json::Value> doc = json::parse(line);
    if (!doc) {
        return std::nullopt;
    }
    const json::Value* version = doc->find("v");
    const std::string_view status = doc->string_at("status");
    if (version == nullptr || version->kind != json::Value::Kind::Number || version->number != 1 ||
        !(status == "accepted" || status == "in_progress" || status == "completed" || status == "rejected" || status == "failed")) {
        return std::nullopt;
    }
    return MuteOutcome{std::string(status), std::string(doc->string_at("reason").substr(0, kSupervisorReasonMax))};
}

class ChannelSupervisor final : public Supervisor {
public:
    explicit ChannelSupervisor(SupervisorChannel& channel) : channel_(channel) {}

    MuteOutcome mute() override {
        const Exchange e = channel_.exchange(kSupervisorMuteRequest);
        if (e.delivery == Delivery::NotSent) {
            return {"failed", "supervisor not reachable: use the physical button"};
        }
        if (e.delivery == Delivery::Answered) {
            if (std::optional<MuteOutcome> outcome = parse_supervisor_reply(e.reply)) {
                return *outcome;
            }
        }
        return {};  // it may or may not have muted: neither is claimed
    }

private:
    SupervisorChannel& channel_;
};

}  // namespace synwave::hmi
