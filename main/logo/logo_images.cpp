// =============================================================================
// SYNWAVE - main/logo/logo_images.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// See logo_images.hpp. The firmware unpacks with the inflate of the chip's ROM, the screen simulator with zlib.
#include "logo_images.hpp"

#include <cstdlib>

#ifdef ESP_PLATFORM
#include "miniz.h"
#else
#include <zlib.h>
#endif

extern "C" const std::uint8_t synwave_logo_data[];

namespace synwave::hmi::logo {

namespace {

lv_image_dsc_t g_images[kAssets];

bool unpack(const std::uint8_t* packed, std::size_t packed_size, std::uint8_t* out, std::size_t out_size) {
#ifdef ESP_PLATFORM
    // its state is about 11 KB: never on the stack of the caller
    auto* state = static_cast<tinfl_decompressor*>(std::malloc(sizeof(tinfl_decompressor)));
    if (state == nullptr) {
        return false;
    }
    tinfl_init(state);
    std::size_t taken = packed_size;
    std::size_t written = out_size;
    const tinfl_status status =
        tinfl_decompress(state, packed, &taken, out, out, &written, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    std::free(state);
    return status == TINFL_STATUS_DONE && written == out_size;
#else
    uLongf written = static_cast<uLongf>(out_size);
    return uncompress(out, &written, packed, static_cast<uLong>(packed_size)) == Z_OK && written == out_size;
#endif
}

}  // namespace

const lv_image_dsc_t* image(Id id) {
    lv_image_dsc_t& made = g_images[id];
    if (made.data != nullptr) {
        return &made;
    }
    const Asset& asset = kTable[id];
    auto* pixels = static_cast<std::uint8_t*>(std::malloc(asset.raw));
    if (pixels == nullptr) {
        return nullptr;
    }
    if (!unpack(synwave_logo_data + asset.offset, asset.packed, pixels, asset.raw)) {
        std::free(pixels);
        return nullptr;
    }
    made.header.magic = LV_IMAGE_HEADER_MAGIC;
    made.header.cf = asset.format == Format::A8 ? LV_COLOR_FORMAT_A8
                                                : (asset.format == Format::Rgb565 ? LV_COLOR_FORMAT_RGB565 : LV_COLOR_FORMAT_RGB565A8);
    made.header.w = asset.width;
    made.header.h = asset.height;
    made.header.stride = asset.format == Format::A8 ? asset.width : asset.width * 2;
    made.data_size = static_cast<std::uint32_t>(asset.raw);
    made.data = pixels;
    return &made;
}

void release(Id id) {
    lv_image_dsc_t& made = g_images[id];
    if (made.data == nullptr) {
        return;
    }
    lv_image_cache_drop(&made);
    std::free(const_cast<std::uint8_t*>(made.data));
    made.data = nullptr;
}

}  // namespace synwave::hmi::logo
