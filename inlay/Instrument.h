#pragma once

#include <JuceHeader.h>
#include <memory>
#include <vector>

namespace Inlay {

struct Period {
    int frame;
    float length;
};

struct Sample {
    juce::File file;
    juce::AudioBuffer<float> audio;
    double rate {};
    std::vector<Period> periods;
    float pitch = -1.f;
    int spectralNote = -1;
    juce::Path overview;
};

struct Zone {
    std::shared_ptr<const Sample> sample;
    int root = 60;
    int low {};
    int high = 127;
    int velocity = 127;
    int start {};
    int end {};
    int tune {};
    bool review {};
};

struct Instrument {
    juce::String name;
    std::vector<Zone> zones;

    const Zone* find(int note, int velocity) const;
    void map();
    void split(int index, int low);
    juce::ValueTree save() const;
    static Instrument restore(const juce::ValueTree&, juce::String& error);
};

struct Import {
    Instrument result;
    juce::String error;
    int selection {};

    void load(const juce::StringArray&, const Instrument& current, std::atomic<bool>& cancelled,
            juce::Range<int> region = {}, int relink = -1);
};

}
