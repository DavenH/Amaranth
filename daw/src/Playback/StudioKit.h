#pragma once

#include "Playback/Nodes.h"
#include "Project/Kit.h"
#include "Project/AudioAsset.h"

namespace Daw {

class StudioKit final : public InternalNode {
public:
    explicit StudioKit(const Timeline& timeline, bool taps = false);
    bool acceptsMidi() const override { return true; }
    using Sounds = std::array<AudioAsset::Ptr, Kit::size>;
    static const Sounds& defaults();
    bool updateSamples(Tree track, double rate, juce::SpinLock& lock, juce::StringArray& errors);
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

private:
    struct Voice {
        std::shared_ptr<const AudioAsset::Samples> sample;
        int start = 0;
        int end = 0;
        int position = 0;
        float gain = 0.f;
    };

    void mix(juce::AudioBuffer<float>& buffer, int start, int length);

    const Timeline& clock;
    std::array<Voice, Kit::size> voices;
};

}
