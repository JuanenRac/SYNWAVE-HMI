// =============================================================================
// SYNWAVE - main/logo/logo_assets.h
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Generated: the layers of the logos in logo_assets.z, each compressed with zlib. x and y are the place of a layer of the
// splash on the 1024 x 600 screen.
#pragma once

#include <cstddef>
#include <cstdint>

namespace synwave::hmi::logo {

enum class Format : std::uint8_t { Rgb565, Rgb565A8, A8 };

struct Asset {
    Format format;
    std::uint16_t width, height;
    std::int16_t x, y;
    std::size_t offset, packed, raw;
};

enum Id { kBase, kGlow, kWave1, kWave2, kHalo, kMark, kArc1, kArc2, kArc3, kWord, kShimmer, kAbout, kAssets };

constexpr Asset kTable[kAssets] = {
    {Format::Rgb565, 1024, 600, 0, 0, 0, 37501, 1228800},  // base
    {Format::A8, 602, 270, 211, 45, 37501, 15752, 162540},  // glow
    {Format::Rgb565A8, 1024, 40, 0, 283, 53253, 18811, 122880},  // wave1
    {Format::Rgb565A8, 1024, 19, 0, 294, 72064, 3557, 58368},  // wave2
    {Format::A8, 368, 224, 322, 65, 75621, 24283, 82432},  // halo
    {Format::Rgb565A8, 338, 192, 338, 81, 99904, 21190, 194688},  // mark
    {Format::Rgb565A8, 54, 118, 646, 66, 121094, 5400, 19116},  // arc1
    {Format::Rgb565A8, 67, 163, 681, 39, 126494, 7489, 32763},  // arc2
    {Format::Rgb565A8, 80, 207, 716, 12, 133983, 9367, 49680},  // arc3
    {Format::Rgb565A8, 884, 83, 98, 333, 143350, 20958, 220116},  // word
    {Format::Rgb565A8, 130, 89, 195, 330, 164308, 3193, 34710},  // shimmer
    {Format::Rgb565, 850, 148, 0, 0, 167501, 22844, 251600},  // about
};

}  // namespace synwave::hmi::logo
