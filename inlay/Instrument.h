#pragma once

#include <JuceHeader.h>
#include <memory>
#include <vector>

#include "Algo/PolyphaseSinc.h"
#include "Audio/SampleStream.h"

namespace Inlay {

using SampleKernel = Amaranth::PolyphaseSinc<64, 256>;

struct Period {
    int frame;
    float length;
};

struct Sample : Amaranth::CachedAudio {
    std::vector<Period> periods;
    float pitch = -1.f;
    int spectralNote = -1;
    juce::Image overview;

    juce::AudioBuffer<float> previewMono() const;
    std::shared_ptr<const Sample> withAttack(int start) const;
};

struct Zone {
    std::shared_ptr<const Sample> sample;
    int root = 60;
    int low {};
    int high = 127;
    int velocityHint = 127;
    juce::Range<int> velocities { 1, 128 };
    float gainDb {};
    int start {};
    int end {};
    int tune {};
    bool review {};

    int velocityEdge(bool lower) const {
        return lower ? velocities.getStart() : velocities.getEnd() - 1;
    }
};

struct Instrument {
    juce::String name;
    std::vector<Zone> zones;

    const Zone* find(int note, int velocity) const;
    enum class Splits { Midpoints, Preserve };
    void map(Splits splits = Splits::Midpoints);
    juce::Range<int> choices(int index, bool lower) const;
    int boundary(int index, bool lower) const;
    void split(int index, int low);
    juce::Range<int> velocityChoices(int index, bool lower) const;
    void setVelocity(int index, bool lower, int value);
    juce::ValueTree save() const;
    static Instrument restore(const juce::ValueTree&, juce::String& error);
};

struct Import {
    enum class Action { Add, Replace, ReplaceMap, Relink };
    Action action = Action::Add;
    Instrument result;
    juce::String error;
    int selection {};

    void load(const juce::StringArray&, const Instrument& current, std::atomic<bool>& cancelled,
            juce::Range<int> region = {}, int relink = -1);
};

}
