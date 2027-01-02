#pragma once

#include "Instrument.h"

namespace Inlay {

struct Settings {
    juce::ADSR::Parameters envelope;
    bool cycles = true;
    float overlap = .25f;
};

class Playback {
public:
    void reset(double sampleRate);
    void process(const Instrument&, const Settings&, juce::AudioBuffer<float>&, const juce::MidiBuffer&, int audition);

    std::atomic<int> playing { -1 };
    std::atomic<float> cursor {};

private:
    struct Voice {
        const Zone* zone {};
        int key {};
        int channel {};
        int periodIndex {};
        uint64_t age {};
        double time {};
        double speed {};
        double shift {};
        double phase {};
        float volume {};
        float overlap {};
        bool cycles {};
        juce::ADSR envelope;

        float period();
        void render(juce::AudioBuffer<float>&, int start, int count);
    };

    void trigger(const Instrument&, const Settings&, int channel, int key, int velocity);
    void release(int channel, int key);
    void render(juce::AudioBuffer<float>&, int start, int count);

    std::array<Voice, 32> voices;
    double rate = 44100.;
    int preview = -1;
    uint64_t sequence {};
};

}
