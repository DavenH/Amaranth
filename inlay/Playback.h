#pragma once

#include "Instrument.h"
#include "Automation/ControlBend.h"

namespace Inlay {

// Fraction of the second read at this point in the cycle.
inline float cycleMix(double phase, float overlap) {
    if (overlap <= 0.f) {
        return phase >= .5 ? 1.f : 0.f;
    }
    const float t = juce::jlimit(0.f, 1.f, (float) ((phase - .5) / overlap + .5));
    return t * t * (3.f - 2.f * t);
}

using Bends = std::array<Amaranth::ControlBend, 3>;

struct Settings {
    Bends bends;
    juce::ADSR::Parameters envelope;
    bool cycles = true;
    bool offline {};
    float overlap = .25f;
};

struct Audition {
    enum Action : uint8_t { Idle, KeyOn, KeyOff, Play, Stop };
    Action action = Idle;
    uint8_t key {};
    uint8_t velocity {};
    int frame {};
    unsigned generation {};
};

class Playback {
public:
    Playback();
    void enqueue(Audition);
    void discardRequests() { ++generation; }
    void prepareSources(const Instrument&);
    void reset(double sampleRate);
    void process(const Instrument&, const Settings&, juce::AudioBuffer<float>&, const juce::MidiBuffer&);

    std::atomic<int> playing { -1 };
    std::atomic<int> playingZone { -1 };
    std::atomic<bool> auditioning {};
    std::atomic<float> cursor {};

private:
    struct Voice {
        const Zone* zone {};
        const SampleKernel* kernel {};
        int key {};
        int channel {};
        int periodIndex {};
        uint64_t age {};
        double time {};
        double step {};
        double phaseStep {};
        double phase {};
        float volume {};
        float overlap {};
        bool released {};
        float fadeStep {};
        float startGain {};
        float stopGain {};
        float endFade {};
        juce::ADSR envelope;
        Bends bends;
        float linear {};
        float shaped {};
        float releaseStart {};
        float releaseGain {};
        bool attacking {};

        using Window = Amaranth::SampleStream::Window;

        bool active() const;
        float nextGain();
        float advance();
        float period();
        void advancePhase(float length);
        void renderNative(juce::AudioBuffer<float>&, int& start, int end, const Window&);
        template<bool mono>
        void renderFiltered(juce::AudioBuffer<float>&, int& start, int end, const Window&);
        void render(juce::AudioBuffer<float>&, int start, int count, Amaranth::SampleStream&, int lane, bool offline);
    };

    void audition(const Instrument&, const Settings&, Audition);
    void trigger(const Instrument&, const Settings&, int channel, int key, int velocity, int frame = 0);
    void release(int channel, int key);
    void render(juce::AudioBuffer<float>&, int start, int count);

    // Single producer on the message thread. A new map invalidates queued
    // gestures without touching the audio thread's read position.
    std::array<Audition, 64> requests;
    juce::AbstractFifo fifo { (int) requests.size() };
    std::atomic<unsigned> generation {};
    std::atomic<bool> overflow {};
    static constexpr int voiceCount = 32;
    std::array<Voice, voiceCount> voices;
    Amaranth::SampleStream streams { voiceCount };
    bool offline {};
    double rate = 44100.;
    uint64_t sequence {};
};

}
