#pragma once

#include <JuceHeader.h>

#include "Midi/CanvasChromePalette.h"
#include "Midi/Sequence.h"

namespace Amaranth::MidiPatternMiniMap {

juce::Range<int> pitchRange(int lowest, int highest, int minimumSpan, int margin);
juce::Range<int> pitchRange(
        const PresetMidiSequence& sequence, int minimumSpan, int margin);
void paintNotes(
        juce::Graphics& graphics,
        const PresetMidiSequence& sequence,
        juce::Rectangle<float> bounds,
        juce::Range<int> pitches, juce::Colour colour = juce::Colour(0xff79b8ff),
        const std::array<juce::Colour, 12>* pitchesByClass = nullptr);
void paintControls(
        juce::Graphics& graphics,
        const PresetMidiSequence& sequence,
        juce::Rectangle<float> bounds,
        int controller, juce::Colour colour = CanvasChromePalette::patternAutomation);

class RecordingTrace {
public:
    void paint(juce::Graphics&, const std::vector<PresetMidiControl>& points,
            juce::Rectangle<float> area, juce::Range<double> seconds, bool handles);

private:
    juce::Image layer;
    juce::Range<double> window;
    double start = 0.;
    size_t rendered = 0;
};

}
