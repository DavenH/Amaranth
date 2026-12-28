#pragma once

#include "EffectKnobPresentation.h"

namespace DelayPresentation {

using KnobSpec = EffectKnobPresentation::Spec;

// Index/order is CycDelay::DelayParam; defaults remain in its parameter state.
KnobSpec knob(int index, int rowWidth);

}
