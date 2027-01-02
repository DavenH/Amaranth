#pragma once

#include <Automation/ControlBend.h>

namespace CycleDsp {

// All levels and widths are in dB. The knee rounds the positive part of
// input - threshold before we deform the compressed leg.
class CompressorCurve {
public:
    void configure(float thresholdDb, float ratio, float widthDb, Amaranth::ControlBend bend = {});
    float reduction(float inputDb) const;
    float threshold() const { return thresholdDb; }
    float ratio() const { return ratioValue; }
    float width() const { return widthDb; }
    const Amaranth::ControlBend& bend() const { return shape; }

private:
    static constexpr int intervals = 512;
    std::array<float, intervals + 1> compressed {};
    Amaranth::ControlBend shape;
    float thresholdDb {};
    float ratioValue { 1.f };
    float widthDb {};
};

}
