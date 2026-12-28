#include <Qt>

#include <UI/Presentation/WorkspaceShortcutPresentation.h>

#include "WorkspaceShortcutInput.h"
#include "presentation/QtInputModifiers.h"

namespace CycleQt {

WorkspaceShortcutInput::WorkspaceShortcutInput(QObject* parent) : QObject(parent) {
}

bool WorkspaceShortcutInput::handleKey(int key, int modifiers) {
    auto flags = Qt::KeyboardModifiers(modifiers);
  #if JUCE_LINUX
    // JUCE X11 maps keypad Add to '+', retaining Shift but no keypad-location
    // modifier. Keypad Subtract maps soft hyphen, so it does not match '-'.
    if (key == Qt::Key_Plus) {
        flags &= ~Qt::KeypadModifier;
    }
  #endif
    constexpr auto supported = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    if ((flags & ~supported) != Qt::NoModifier || (flags.testFlag(Qt::MetaModifier)
            && qtInputModifiers(Qt::MetaModifier).getRawFlags() == 0)) {
        return false;
    }
    const auto* facts = WorkspaceShortcutPresentation::shortcut(juce::KeyPress(key, qtInputModifiers(flags), 0));
    if (facts == nullptr) {
        return false;
    }
    const auto action = facts->action;
    switch (action) {
        case WorkspaceShortcutPresentation::Action::ToggleSpectrumDomain:
            Q_EMIT spectrumDomainToggleRequested();
            break;
        case WorkspaceShortcutPresentation::Action::ShowEffects:
            Q_EMIT effectsRequested();
            break;
        case WorkspaceShortcutPresentation::Action::ShowWaveform:
            Q_EMIT waveformRequested();
            break;
        case WorkspaceShortcutPresentation::Action::SetAdditiveMode:
            Q_EMIT spectrumModeRequested(0);
            break;
        case WorkspaceShortcutPresentation::Action::SetFilterMode:
            Q_EMIT spectrumModeRequested(1);
            break;
    }
    // Dispatch may synchronously destroy this object; a matched key is handled.
    return true;
}

}
