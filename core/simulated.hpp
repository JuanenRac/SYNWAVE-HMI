// =============================================================================
// SYNWAVE - core/simulated.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Whether anything the screen holds is simulated. The screen says it once, in a corner of every page, so this looks at
// every answer that carries the mark: one of them is enough. What was not read counts as nothing.
#pragma once

#include "detail.hpp"
#include "editing.hpp"
#include "ews.hpp"
#include "monitor.hpp"
#include "preflight.hpp"
#include "audio_view.hpp"
#include "processor_view.hpp"

namespace synwave::hmi {

inline bool details_simulated(const Details& d) {
    if (!d.valid) {
        return false;
    }
    if (d.simulated || (!d.arm.id.empty() && d.arm.simulated)) {
        return true;
    }
    for (const Reading& reading : d.readings) {
        if (!reading.hardware) {
            return true;
        }
    }
    for (const FmChannel& channel : d.fm) {
        if (!channel.hardware) {
            return true;
        }
    }
    for (const DabChannel& channel : d.dab) {
        if (!channel.hardware) {
            return true;
        }
    }
    return false;
}

inline bool data_simulated(const Details& detail, const PowerView& power, const HistoryView& history, const AnalyzerView& analyzer,
                           const EwsView& ews, const PreflightView& preflight, const edit::LevelDoc* level,
                           const ProcessorView* processor = nullptr,
                           const AudioView* audio = nullptr) {
    return details_simulated(detail) || (power.valid && power.simulated) || (history.loaded && history.any && history.simulated) ||
           (analyzer.has_reading && (analyzer.simulated || analyzer.waterfall.simulated)) || (ews.loaded && ews.simulated) ||
           (preflight.loaded && preflight.simulated) || (level != nullptr && level->loaded && level->simulated) ||
           (processor != nullptr && processor->loaded && processor->simulated) ||
           (audio != nullptr && audio->any_simulated());
}

}  // namespace synwave::hmi
