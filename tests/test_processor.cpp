// =============================================================================
// SYNWAVE - tests/test_processor.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The reading of the audio processor and the bodies that change it.
#include <cstdio>
#include <string>

#include "processor_sample.hpp"
#include "processor_view.hpp"

using namespace synwave::hmi;

namespace {

int g_failures = 0;

void check(bool good, const char* what) {
    if (!good) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

}  // namespace

int main() {
    const ProcessorView view = parse_processor(processor_sample::view());
    check(view.loaded && view.simulated, "the answer is read");
    check(view.has(true) && view.has(false), "FM and DAB are apart");
    const ProcessorUnit* fm = view.unit(true, 1);
    check(fm != nullptr && fm->on && !fm->bypass && fm->id == "fm:1", "the unit fm:1");
    check(view.unit(true, 2) != nullptr && !view.unit(true, 2)->on, "a unit that is off");
    check(view.unit(false, 3) == nullptr, "a unit that is not there");
    check(!view.fm_stages.empty() && !view.dab_stages.empty(), "the stages of both");
    check(!parse_processor("{}").loaded && !parse_processor("nonsense").loaded, "a bad answer is not loaded");

    const ProcessorValue* ratios = fm->value("multiband_ratio");
    check(ratios != nullptr && ratios->numbers.size() == 5, "one value for each band");
    check(processor_literal(*ratios).front() == '[', "several values are a list");
    const ProcessorValue* agc = fm->value("agc");
    check(agc != nullptr && agc->is_switch && agc->on, "a switch");

    check(processor_on_body(true) == "{\"on\":true}", "the body of on");
    check(processor_bypass_body(false) == "{\"bypass\":false}", "the body of bypass");
    check(processor_preset_body("user:1") == "{\"preset\":\"user:1\"}", "the body of a preset");
    check(processor_value_body("drive_db", "1.5") == "{\"values\":{\"drive_db\":1.5}}", "the body of a value");
    check(processor_save_body(*fm, "a \"b\"").find("\"name\":\"a \\\"b\\\"\"") != std::string::npos, "the name is quoted");
    check(processor_unit_path("fm:1") == "/api/processor/units/fm:1", "the route of a unit");

    ProcessorParam param;
    param.minimum = -12;
    param.maximum = 18;
    check(processor_typed(param, "1,5").value_or(0) == 1.5, "a comma is a point");
    check(!processor_typed(param, "19") && !processor_typed(param, "") && !processor_typed(param, "3x"), "what is out of range is not sent");

    const ProcessorFrame frame = parse_processor_frame(processor_sample::meters_fm());
    check(frame.loaded && frame.unit == "fm:1" && frame.mpx, "the meters of FM");
    check(frame.runs("limiter") && !frame.runs("low_cut"), "only the stages that work are marked");
    check(frame.band_reduction.size() == 5 && frame.output_spectrum.size() == kProcessorBands, "bands and spectrum");
    const ProcessorFrame dab = parse_processor_frame(processor_sample::meters_dab());
    check(dab.loaded && !dab.mpx && dab.leveller_gain && !dab.agc_gain, "the meters of DAB");

    return g_failures == 0 ? 0 : 1;
}
