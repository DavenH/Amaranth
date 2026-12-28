#include "QtInputModifiers.h"

namespace CycleQt {

juce::ModifierKeys qtInputModifiers(Qt::KeyboardModifiers modifiers, Qt::MouseButtons buttons) {
    int flags {};
    if (modifiers.testFlag(Qt::ShiftModifier)) {
        flags |= juce::ModifierKeys::shiftModifier;
    }
    if (modifiers.testFlag(Qt::ControlModifier)) {
        flags |= juce::ModifierKeys::ctrlModifier;
    }
    if (modifiers.testFlag(Qt::AltModifier)) {
        flags |= juce::ModifierKeys::altModifier;
    }
  #if JUCE_MAC
    if (modifiers.testFlag(Qt::MetaModifier)) {
        flags |= juce::ModifierKeys::commandModifier;
    }
  #endif
    if (buttons.testFlag(Qt::LeftButton)) {
        flags |= juce::ModifierKeys::leftButtonModifier;
    }
    if (buttons.testFlag(Qt::RightButton)) {
        flags |= juce::ModifierKeys::rightButtonModifier;
    }
    if (buttons.testFlag(Qt::MiddleButton)) {
        flags |= juce::ModifierKeys::middleButtonModifier;
    }
    return juce::ModifierKeys(flags);
}

}
