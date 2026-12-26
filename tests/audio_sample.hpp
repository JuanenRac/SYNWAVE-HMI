// =============================================================================
// SYNWAVE - tests/audio_sample.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// SIMULATED answers of GET /api/audio and /api/audio/meters.
#pragma once

#include <string>

namespace synwave::hmi::audio_sample {

inline std::string view() {
    return R"({"status":"ok","data":{"listen":true,"sources":[
{"id":"station:1","kind":"station","name":"Radio Uno","points":[{"point":"stream","simulated":false},{"point":"encoder_in","simulated":false},{"point":"encoder_out","simulated":true}]},
{"id":"fm:1","kind":"processor","name":"FM 1","points":[{"point":"processor_in","simulated":false},{"point":"processor_out","simulated":true}]}]}})";
}

inline std::string meters() {
    return R"({"status":"ok","data":{"source":"station:1","points":[
{"point":"stream","simulated":false,"peak_dbfs":[-6.0,-7.5],"rms_dbfs":[-18.0,-19.0]},
{"point":"encoder_in","simulated":false,"peak_dbfs":[-4.0,-4.5],"rms_dbfs":[-16.0,-16.5]},
{"point":"encoder_out","simulated":true,"peak_dbfs":[-4.2,-4.7],"rms_dbfs":null}]}})";
}

}  // namespace synwave::hmi::audio_sample
