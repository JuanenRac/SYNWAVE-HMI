// =============================================================================
// SYNWAVE - main/meter_widget.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// One channel of the segmented level meter (core/meter.hpp) as an LVGL object that moves by itself.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>

#include "lvgl.h"

namespace synwave::hmi {

lv_obj_t* meter_bar_create(lv_obj_t* parent, int width, int height);
// The latest reading; without one the meter is dark.
void meter_bar_set(lv_obj_t* bar, const std::optional<float>& peak, const std::optional<float>& average);

// Where the meter takes newer readings from, asked at its own pace: true when it gave them; false keeps the ones set.
using MeterSource = std::function<bool(std::optional<float>& peak, std::optional<float>& average)>;
void meter_bar_source(lv_obj_t* bar, MeterSource source);

// The figures of the scale under a meter of this width.
lv_obj_t* meter_scale_create(lv_obj_t* parent, int width, std::uint32_t color, const lv_font_t* font);

}  // namespace synwave::hmi
