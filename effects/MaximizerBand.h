#pragma once

#include <Automation/ControlBend.h>

#include "Processor.h"

namespace Effects {

struct MaximizerBand {
    enum Parameter { Threshold, Ratio, Makeup, Width, BendX, BendY, Sharpness, Count };

    MaximizerBand(AudioProcessorValueTreeState& state, String prefix, String title) :
            name(title) {
        const String suffix[] { "", "Ratio", "Gain", "Knee", "BendX", "BendY", "Sharpness" };
        for (int i = 0; i < Count; ++i) {
            parameters[i] = dynamic_cast<AudioParameterFloat*>(state.getParameter(prefix + suffix[i]));
            jassert(parameters[i]);
        }
    }

    float value(Parameter p) const { return parameters[p]->get(); }
    Amaranth::ControlBend bend() const { return { { value(BendX), value(BendY) }, value(Sharpness) }; }

    String name;
    AudioParameterFloat* parameters[Count] {};
    std::atomic<int> reduction {};
};

std::unique_ptr<Component> createMaximizerEditor(MaximizerBand (&bands)[3], int plotHeight);

}
