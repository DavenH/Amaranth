#pragma once

#include "../../Util/CycleEnums.h"

namespace SpectrumAuthoringPresentation {

// The concrete Spectrum2D's inherited Panel2D paint facts.
struct Style {
    bool cyclicLines { false };
    bool alwaysDrawDepthLines { true };
    bool guidePathsApplicable { true };
    bool speedPathsApplicable { true };
};

inline bool scratchApplicable(int viewStage) {
    return viewStage >= ViewStages::PostEnvelopes;
}

}
