#pragma once

#include "Playback/Nodes.h"
#include "Project/Kit.h"

namespace Daw {

class StudioKit final : public InternalNode {
public:
    StudioKit();
    bool acceptsMidi() const override { return true; }
    void prepareToPlay(double rate, int) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

private:
    struct Voice {
        juce::AudioBuffer<float> sample;
        int position = 0;
        float gain = 0.f;
    };

    void mix(juce::AudioBuffer<float>& buffer, int start, int length);

    std::array<Voice, Kit::size> voices;
};

}
