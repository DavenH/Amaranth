#pragma once

#include "Playback/Nodes.h"
#include "Project/AudioAsset.h"

namespace Daw {

class AudioClips final : public InternalNode {
public:
    explicit AudioClips(const Timeline& timeline);
    bool schedule(Tree track, double tempo, double rate, juce::SpinLock& lock);
    void processBlock(juce::AudioBuffer<float>& output, juce::MidiBuffer&) override;

private:
    struct Span {
        std::shared_ptr<const AudioAsset::Samples> audio;
        juce::int64 start;
        juce::int64 end;
        int offset;
        float gain;
        juce::int64 latest = 0;
    };

    static juce::int64 index(std::vector<Span>& clips, int begin, int end);
    void mix(juce::AudioBuffer<float>& output, int begin, int end) const;

    const Timeline& clock;
    std::vector<Span> clips;
};

}
