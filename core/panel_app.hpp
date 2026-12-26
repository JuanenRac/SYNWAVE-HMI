// =============================================================================
// SYNWAVE - core/panel_app.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The loop of the display: moves the bytes of the port through PanelLink and says what there is to show. It owns no
// driver and no clock, so that the firmware and the host tests run the same code.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "panel_link.hpp"

namespace synwave::hmi {

class SerialPort {
public:
    virtual ~SerialPort() = default;
    // Waits `wait_ms` at most for bytes; returns how many were read, 0 when there is none.
    virtual std::size_t read(char* data, std::size_t size, std::uint32_t wait_ms) = 0;
    // Writes all of it, waiting a moment for room at most: without a reader the bytes are dropped.
    virtual bool write(std::string_view data) = 0;
};

struct PanelView {
    bool linked = false;
    EquipmentState state = EquipmentState::Unknown;
    MuteStatus mute = MuteStatus::None;
    int commissioned = -1;
    int modes = -1;  // kModeFm | kModeDab, -1 not said
    std::shared_ptr<const FactoryProfile> equipment;
    bool operator==(const PanelView& o) const {
        return linked == o.linked && state == o.state && mute == o.mute && commissioned == o.commissioned && modes == o.modes &&
               (equipment == nullptr ? std::string() : to_json(*equipment)) ==
                   (o.equipment == nullptr ? std::string() : to_json(*o.equipment));
    }
    bool operator!=(const PanelView& o) const { return !(*this == o); }
};

inline const char* name_of(EquipmentState state) {
    switch (state) {
        case EquipmentState::Standby: return "standby";
        case EquipmentState::Transmitting: return "transmitting";
        case EquipmentState::RfMuted: return "rf muted";
        case EquipmentState::Alarm: return "alarm";
        default: return "unknown";
    }
}

inline const char* name_of(MuteStatus status) {
    switch (status) {
        case MuteStatus::Pending: return "pending";
        case MuteStatus::Accepted: return "accepted";
        case MuteStatus::InProgress: return "in progress";
        case MuteStatus::Completed: return "completed";
        case MuteStatus::Rejected: return "rejected";
        case MuteStatus::Failed: return "failed";
        case MuteStatus::Unconfirmed: return "unconfirmed";
        default: return "none";
    }
}

class PanelApp {
public:
    static constexpr std::size_t kChunk = 512;
    static constexpr int kChunksPerStep = 16;  // a port that never stops talking cannot starve the loop

    explicit PanelApp(SerialPort& port) : port_(port) {}

    // One turn of the loop. `clock` gives milliseconds that do not wrap; it is read again after the wait.
    template <class Clock>
    PanelView step(Clock&& clock, std::uint32_t wait_ms) {
        char chunk[kChunk];
        for (int i = 0; i < kChunksPerStep; ++i) {
            const std::size_t got = port_.read(chunk, sizeof chunk, i == 0 ? wait_ms : 0);
            if (got == 0) {
                break;
            }
            link_.receive(std::string_view(chunk, got), clock());
        }
        const std::uint64_t now = clock();
        const std::string out = link_.tick(now);
        if (!out.empty() && !port_.write(out)) {
            ++dropped_writes_;
        }
        return {link_.linked(now), link_.led_state(now), link_.mute_status(), link_.commissioned(now), link_.modes(now), link_.equipment(now)};
    }

    PanelLink& link() { return link_; }
    // Bytes of an extra frame, from the task that runs step().
    bool send(std::string_view bytes) { return port_.write(bytes); }

    std::uint32_t dropped_writes() const { return dropped_writes_; }

private:
    SerialPort& port_;
    PanelLink link_;
    std::uint32_t dropped_writes_ = 0;
};

}  // namespace synwave::hmi
