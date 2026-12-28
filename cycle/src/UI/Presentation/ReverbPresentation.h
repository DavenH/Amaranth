#pragma once

#include "EffectKnobPresentation.h"

namespace ReverbPresentation {

// Index/order is ReverbEffect::Params; invalid indices retain the original name error.
EffectKnobPresentation::Spec knob(int index, int rowWidth);

}
