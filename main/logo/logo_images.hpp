// =============================================================================
// SYNWAVE - main/logo/logo_images.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The layers of the logos (logo_assets.h) as LVGL images. A layer is unpacked into the external RAM when it is first asked
// for and kept until it is released. Call from the task that owns LVGL (or with its lock held).
#pragma once

#include "logo_assets.h"
#include "lvgl.h"

namespace synwave::hmi::logo {

// Null when there is no memory or the data does not unpack: the screen then does without that layer.
const lv_image_dsc_t* image(Id id);
// Gives its memory back. Nothing on the screen may still show it.
void release(Id id);

}  // namespace synwave::hmi::logo
