#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <memory>
#include <vector>

namespace Amaranth {

// Source positions always refer to the original file, including after trimming.
// Prepare on a loader thread and keep immutable while published.
struct CachedAudio {
    juce::File file;
    double rate {};
    int frames {};
    juce::AudioBuffer<float> audio;

    bool load(juce::AudioFormatManager&, const juce::File&, int maxFrames);
    bool prepareAttack(const CachedAudio& source, int start, double seconds, int padding);
    bool makeResident();
    bool streamed() const { return frames > audio.getNumSamples(); }
    int attackStart() const { return startFrame; }
    int64_t decodedBytes() const { return (int64_t) frames * audio.getNumChannels() * sizeof(float); }
    bool readAll(juce::AudioBuffer<float>& destination) const;

private:
    friend class SampleStream;
    uint32_t id {};
    int first {}, startFrame {}, endFrame {}, guard {};
    juce::Time modified;
};

// One worker per player. Each lane supports one independent, forward-moving
// cursor. Window data stays valid until the next read on the same lane.
class SampleStream final : private juce::Thread {
public:
    explicit SampleStream(int laneCount);
    ~SampleStream() override;

    struct Window {
        const juce::AudioBuffer<float>* audio {};
        int first {}; // Absolute frame at audio[0], including leading padding.
        int end {};   // Exclusive end for the cursor, before trailing padding.
        bool failed {};
    };

    // Non-realtime, before publishing a replacement set of sources.
    void prepare(const std::vector<const CachedAudio*>& sources);

    // One audio consumer. A null buffer without failure means the page is
    // being read. Only offline callers may wait for it.
    Window read(int lane, const CachedAudio&, int frame, bool offline);
    void release(int lane);

private:
    struct Lane;
    struct Catalog;
    void run() override;
    bool service(Lane&, uint64_t request, int ahead);

    const int count;
    std::unique_ptr<Lane[]> lanes;
    std::unique_ptr<Catalog> catalog;
    juce::AudioFormatManager formats;
};

}
