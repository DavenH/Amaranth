#pragma once

#include <Qt>

#include "JuceHeader.h"

namespace CycleQt {

juce::ModifierKeys qtInputModifiers(Qt::KeyboardModifiers modifiers, Qt::MouseButtons buttons = Qt::NoButton);

}
