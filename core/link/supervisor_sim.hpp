// =============================================================================
// SYNWAVE - core/link/supervisor_sim.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// A simulated supervisor for tests and benches: it follows docs/SUPERVISOR_INTERFACE.md and switches no RF.
#pragma once

#include <string>
#include <string_view>

#include "json.hpp"
#include "supervisor_link.hpp"

namespace synwave::hmi {

class SimulatedSupervisor final : public SupervisorChannel {
public:
    enum class Mode { Normal, Refuses, Silent, Garbage, Unreachable };

    Mode mode = Mode::Normal;
    bool muted = false;
    int requests = 0;

    // The answer line to one request line; empty when this supervisor does not answer.
    std::string handle(std::string_view line) {
        ++requests;
        if (mode == Mode::Silent) {
            return {};
        }
        if (mode == Mode::Garbage) {
            return "not an answer\n";
        }
        const auto doc = json::parse(line);
        const json::Value* v = doc ? doc->find("v") : nullptr;
        if (v == nullptr || v->number != 1 || doc->string_at("action") != "mute") {
            return "{\"v\":1,\"status\":\"rejected\",\"reason\":\"only mute\"}\n";
        }
        if (mode == Mode::Refuses) {
            return "{\"v\":1,\"status\":\"failed\",\"reason\":\"simulated failure\"}\n";
        }
        muted = true;
        return "{\"v\":1,\"status\":\"completed\",\"reason\":\"simulated\"}\n";
    }

    Exchange exchange(std::string_view request) override {
        if (mode == Mode::Unreachable) {
            return {};
        }
        const std::string reply = handle(request);
        return reply.empty() ? Exchange{Delivery::NoAnswer, {}} : Exchange{Delivery::Answered, reply};
    }
};

}  // namespace synwave::hmi
