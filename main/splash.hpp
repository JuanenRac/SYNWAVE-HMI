// =============================================================================
// SYNWAVE - main/splash.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The picture shown while the screen starts: the name, a moving wave and a bar that advances only when a step of the start
// is really done. It lies over the pages, needs nothing of the equipment or of the transport, and goes away by itself
// after the last step. Call every function from the task that owns LVGL (or with its lock held).
#pragma once

namespace synwave::hmi {

// The steps of the start, in their order; the one given is the one that begins now.
enum class BootStep { Touch, Network, Services, Link, Pages, Ready };

constexpr int kBootSteps = static_cast<int>(BootStep::Ready) + 1;

// How much of the start is done when `step` begins: 0 to 100.
constexpr int boot_percent(BootStep step) { return static_cast<int>(step) * 100 / (kBootSteps - 1); }

// On the active display. Once at a time.
void splash_show(int language, int theme, const char* version);
// Nothing without a splash. Ready closes it, after it has been seen for a moment.
void splash_step(BootStep step);
// Takes it away now.
void splash_close();

}  // namespace synwave::hmi
