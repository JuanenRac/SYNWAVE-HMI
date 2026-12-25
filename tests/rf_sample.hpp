// =============================================================================
// SYNWAVE - tests/rf_sample.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Made-up, SIMULATED answers in the shape of SYNWAVE-SERVER for the analyzer screens, used by the host tests and by the
// screen simulator. They are not measurements.
#pragma once

#include <cmath>
#include <cstdio>
#include <string>

namespace synwave::hmi::rf_sample {

inline std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.2f", value);
    return text;
}

inline std::string list(int count, double (*value)(int)) {
    std::string out = "[";
    for (int i = 0; i < count; ++i) {
        out += (i == 0 ? "" : ",") + number(value(i));
    }
    return out + "]";
}

inline const char* const kRfSummary =
    R"({"status":"ok","data":{"enabled":true,"link":"ok","reading":{"options":{"features":{"dab_tii":true,"dab_constellation":true,"dab_impulse_response":true,"dab_mask":true,"dab_mask_trace":true,"fm_mask":true},
"simulation":{"available":true,"fault":"echo","faults":["none","weak_signal","echo","spectral_regrowth","frequency_error","over_deviation","no_tii"]}}},
"mask":{"limits":"other_cases","exceeded":false,"worst_margin_db":3.5,"worst_offset_hz":970000}}})";

inline std::string dab_figures() {
    const std::string offsets = list(301, [](int i) { return -1024000.0 + i * 6826.0; });
    const std::string levels = list(301, [](int i) {
        const double hz = std::fabs(-1024000.0 + i * 6826.0);
        return hz < 768000 ? -26.0 - (i % 5) * 0.4 : -58.0 - (hz - 768000) / 8000 - (i % 7);
    });
    const std::string impulse = list(768, [](int i) {
        const int at = i - 128;
        return at == 0 ? 0.0 : (at == 79 ? -12.0 : (at == 560 ? -14.0 : -52.0 - (i % 9)));
    });
    std::string in, quadrature;
    for (int i = 0; i < 384; ++i) {
        const double angle = 0.7853981633974483 * (2 * (i % 4) + 1);
        const double jitter = 0.08 * std::sin(i * 12.9898);
        in += (i == 0 ? "" : ",") + number(std::cos(angle) + jitter);
        quadrature += (i == 0 ? "" : ",") + number(std::sin(angle) + 0.08 * std::cos(i * 4.1414));
    }
    return R"({"status":"ok","data":{"enabled":true,"link":"ok","reading":{"simulated":true,"sequence":7,"dab":{"status":"ok","mer_db":21.4,"sync":{"frequency_offset_hz":4},"occupancy":{"occupied_bandwidth_hz":1536000},)" +
           std::string(R"("impulse_response":{"step_us":0.48828125,"first_us":-62.5,"guard_us":246.09375,"outside_guard_db":-14,"level_db":)") + impulse +
           R"(},"constellation":{"i":[)" + in + R"(],"q":[)" + quadrature +
           R"(]},"tii":{"null_symbols":2,"transmitters":[{"main_id":12,"sub_id":3,"level_db":0,"delay_us":0},{"main_id":41,"sub_id":9,"level_db":-12,"delay_us":40},{"main_id":null,"sub_id":5,"level_db":-20.5,"delay_us":61.5}]},)" +
           R"("mask":{"status":"ok","masks":{"critical_area":{"passed":false,"worst_margin_db":-4.2,"worst_offset_hz":-780000},"other_cases":{"passed":true,"worst_margin_db":3.5,"worst_offset_hz":970000}},)" +
           R"("limits":{"critical_area":[[770000,-26],[970000,-71],[1750000,-106]],"other_cases":[[970000,-26],[970000,-56],[3000000,-106]]},"trace":{"offset_hz":)" +
           offsets + R"(,"level_db":)" + levels + "}}}}}}";
}

inline std::string fm_figures() {
    const std::string offsets = list(301, [](int i) { return -600000.0 + i * 4000.0; });
    const std::string levels = list(301, [](int i) {
        const double hz = std::fabs(-600000.0 + i * 4000.0);
        return hz < 100000 ? -8.0 - hz / 8000 : -40.0 - (hz - 100000) / 9000 - (i % 6);
    });
    return R"({"status":"ok","data":{"enabled":true,"link":"ok","reading":{"simulated":true,"fm":{"status":"ok","carrier_offset_hz":12,"peak_deviation_hz":68000,"over_deviation":false,"pilot_deviation_hz":6750,"mpx_power_dbr":-1.5,"rds":{"pi":"2C01","ps":"SYNWAVE"},)" +
           std::string(R"("mask":{"status":"ok","mask":"fcc_73_317","passed":true,"worst_margin_db":6.1,"limits":[[120000,240000,-25],[240000,600000,-35],[600000,null,-80]],"trace":{"offset_hz":)") +
           offsets + R"(,"level_db":)" + levels + "}}}}}}";
}

inline const char* const kRfAlarms =
    R"({"status":"ok","data":{"enabled":true,"features":{},"checks":[
{"id":"dab_mask","code":"DAB_MASK_EXCEEDED","unit":"dB","settings":{"enabled":true,"mask":"other_cases"},"state":"ok","value":3.5,"simulated":true,"measured_at":"2030-01-02T10:15:00Z"},
{"id":"fm_mask","code":"RF_FM_MASK_EXCEEDED","unit":"dB","settings":{"enabled":true},"state":"ok","value":6.1,"simulated":true,"measured_at":"2030-01-02T10:15:00Z"},
{"id":"mer","code":"RF_MER_LOW","unit":"dB","settings":{"enabled":true,"min_db":15},"state":"ok","value":21.4,"simulated":true,"measured_at":null},
{"id":"echo","code":"RF_ECHO_OUTSIDE_GUARD","unit":"dB","settings":{"enabled":true,"max_db":-15},"state":"exceeded","value":-14,"simulated":true,"measured_at":null},
{"id":"deviation","code":"RF_DEVIATION_HIGH","unit":"Hz","settings":{"enabled":true,"max_hz":77000},"state":"ok","value":68000,"simulated":true,"measured_at":null},
{"id":"pilot","code":"RF_PILOT_OUT_OF_RANGE","unit":"Hz","settings":{"enabled":false,"min_hz":6000,"max_hz":7500},"state":"off","value":null,"simulated":null,"measured_at":null},
{"id":"frequency","code":"RF_FREQUENCY_ERROR_HIGH","unit":"Hz","settings":{"enabled":false,"max_hz":500},"state":"off","value":null,"simulated":null,"measured_at":null},
{"id":"tii","code":"RF_TII_MISMATCH","unit":null,"settings":{"enabled":true,"expected":["12:3","41:9"]},"state":"unknown","value":["12:3","41:9","?:5"],"simulated":true,"measured_at":null}]}})";

}  // namespace synwave::hmi::rf_sample
