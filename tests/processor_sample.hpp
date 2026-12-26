// =============================================================================
// SYNWAVE - tests/processor_sample.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// SIMULATED answers of the audio processor, in the shape of the server, for the tests and the screen pictures.
#pragma once

#include <string>

namespace synwave::hmi::processor_sample {

inline std::string view() {
    std::string out;
    out += R"json({"status":"ok","data":{"simulated":true,"catalog":{"bands":{"fm":{"stages":[{"id":"low_cut","switch":"low_cut","params":[{"key":"low_cut_hz","type":"number","min":20,"max":100,"unit":"Hz","count":1}]},{"id":"agc","switch":"agc","params":[{"key":"agc_target_db","type":"number","min":-40,"max":-6,"unit":"dB","count":1},{"key":"agc_range_db","type":"number","min":0,"max":24,"unit":"dB","count":1},{"key":"agc_up_db_s","type":"number","min":0.1,"max":20,"unit":"dB/s","count":1},{"key":"agc_down_db_s","type":"number","min":0.1,"max":20,"unit":"dB/s","count":1},{"key":"agc_gate_db","type":"number","min":-70,"max":-20,"unit":"dB","count":1}]},{"id":"multiband","switch":"multiband","params":[{"key":"multiband_crossovers_hz","type":"number","min":40,"max":12000,"unit":"Hz","count":4},{"key":"multiband_threshold_db","type":"number","min":-60,"max":0,"unit":"dB","count":5},{"key":"multiband_ratio","type":"number","min":1,"max":10,"unit":":1","count":5},{"key":"multiband_attack_ms","type":"number","min":0.1,"max":200,"unit":"ms","count":5},{"key":"multiband_release_ms","type":"number","min":10,"max":5000,"unit":"ms","count":5},{"key":"multiband_gain_db","type":"number","min":-12,"max":12,"unit":"dB","count":5}]},{"id":"drive","switch":null,"params":[{"key":"drive_db","type":"number","min":-12,"max":18,"unit":"dB","count":1}]},{"id":"preemphasis","switch":null,"params":[{"key":"preemphasis_us","type":"choice","unit":"\u00b5s","count":1,"choices":["off","50","75"]}]},{"id":"limiter","switch":"limiter","params":[{"key":"limiter_lookahead_ms","type":"number","min":0.1,"max":5,"unit":"ms","count":1},{"key":"limiter_release_ms","type":"number","min":1,"max":1000,"unit":"ms","count":1}]}]},"dab":{"stages":[{"id":"loudness","switch":null,"params":[]},{"id":"slow_gain","switch":null,"params":[]},{"id":"silence_duck","switch":null,"params":[]},{"id":"true_peak","switch":null,"params":[]}]}}},"units":[{"id":"fm:1","band":"fm","channel":1,"on":true,"bypass":false,"values":{"low_cut":false,"low_cut_hz":30,"agc":true,"agc_target_db":-18,"agc_range_db":12,"agc_up_db_s":1,"agc_down_db_s":3,"agc_gate_db":-45,"multiband":true,"multiband_crossovers_hz":[120,500,2000,6000],"multiband_threshold_db":[-24,-24,-24,-24,-24],"multiband_ratio":[3,3,3,3,3],"multiband_attack_ms":[30,20,10,5,3],"multiband_release_ms":[400,300,200,120,80],"multiband_gain_db":[0,0,0,0,0],"drive_db":0,"preemphasis_us":"off","limiter":true,"limiter_lookahead_ms":1.5,"limiter_release_ms":100},"config_lines":[]},{"id":"fm:2","band":"fm","channel":2,"on":false,"bypass":false,"values":{"low_cut":false,"low_cut_hz":30,"agc":true,"agc_target_db":-18,"agc_range_db":12,"agc_up_db_s":1,"agc_down_db_s":3,"agc_gate_db":-45,"multiband":true,"multiband_crossovers_hz":[120,500,2000,6000],"multiband_threshold_db":[-24,-24,-24,-24,-24],"multiband_ratio":[3,3,3,3,3],"multiband_attack_ms":[30,20,10,5,3],"multiband_release_ms":[400,300,200,120,80],"multiband_gain_db":[0,0,0,0,0],"drive_db":0,"preemphasis_us":"off","limiter":true,"limiter_lookahead_ms":1.5,"limiter_release_ms":100},"config_lines":[]},{"id":"dab:1","band":"dab","channel":1,"on":true,"bypass":false,"values":{},"config_lines":[]}],"presets":[{"id":"factory:fm:neutral","band":"fm","name":"Neutral (all stages off)"},{"id":"factory:fm:music","band":"fm","name":"Music"},{"id":"factory:fm:speech","band":"fm","name":"Speech"},{"id":"user:1","band":"fm","name":"Night"}]}})json";
    return out;
}

inline std::string meters_fm() {
    std::string out;
    out += R"json({"status":"ok","data":{"unit":"fm:1","active":["agc","multiband","preemphasis","limiter"],"input":{"peak_dbfs":[-9.2,-10.1],"rms_dbfs":[-19.5,-20.3]},"output":{"peak_dbfs":[-1.4,-1.8],"rms_dbfs":[-12.6,-13.1]},"loudness":{"momentary_lufs":-15.4,"short_lufs":-16.1,"integrated_lufs":-16.8},"reduction":{"agc_gain_db":2.3,"band_reduction_db":[3.1,2.4,1.8,1.2,0.6],"limiter_reduction_db":1.5,"leveller_gain_db":null},"spectrum":{"bands_hz":[31,63,125,250,500,1000,2000,4000,8000,16000],"input_db":[-30,-22,-18,-20,-23,-25,-27,-30,-36,-44],"output_db":[-32,-15,-11,-13,-16,-16,-15,-14,-16,-22]},"mpx":{"deviation_peak_hz":68400,"limit_hz":75000,"pilot_hz":6750,"power_dbr":-0.6}}})json";
    return out;
}

inline std::string meters_dab() {
    std::string out;
    out += R"json({"status":"ok","data":{"unit":"dab:1","active":["loudness","slow_gain","silence_duck","true_peak"],"input":{"peak_dbfs":[-9.2,-10.1],"rms_dbfs":[-19.5,-20.3]},"output":{"peak_dbfs":[-1.4,-1.8],"rms_dbfs":[-12.6,-13.1]},"loudness":{"momentary_lufs":-15.4,"short_lufs":-16.1,"integrated_lufs":-16.8},"reduction":{"agc_gain_db":null,"band_reduction_db":null,"limiter_reduction_db":1.5,"leveller_gain_db":-2.2},"spectrum":{"bands_hz":[31,63,125,250,500,1000,2000,4000,8000,16000],"input_db":[-30,-22,-18,-20,-23,-25,-27,-30,-36,-44],"output_db":[-32,-15,-11,-13,-16,-16,-15,-14,-16,-22]},"mpx":null}})json";
    return out;
}

}  // namespace synwave::hmi::processor_sample
