#pragma once

#include <JuceHeader.h>
#include "Midi/Sequence.h"

namespace Amaranth {

// Local phrase history. Capture only at commit; retain changed event ranges.
class MidiEditHistory {
public:
    explicit MidiEditHistory(const PresetMidiSequence& initial);
    bool commit(const PresetMidiSequence& next);
    bool restore(PresetMidiSequence& sequence, bool redo);

private:
    struct Edit;
    PresetMidiSequence committed;
    PresetMidiSequence* target {};
    juce::UndoManager manager;
};

}
