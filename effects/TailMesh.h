#pragma once

#include <JuceHeader.h>

namespace Effects {

struct TailMesh {
    static constexpr int bands = 10;
    static constexpr int maxSlices = 16;
    static constexpr float defaultSharpness = 0.45f;
    static constexpr float range = 18.f;
    static constexpr float firstHz = 31.25f;

    struct Slice {
        float time;
        std::array<float, bands> db {};
        std::array<float, bands> sharpness;

        Slice(float position) : time(position) { sharpness.fill(defaultSharpness); }

        bool operator==(const Slice& other) const {
            return time == other.time && db == other.db && sharpness == other.sharpness;
        }
    };

    std::vector<Slice> slices { { 0 }, { 0.5f }, { 1 } };

    int selectOrInsert(float time, float tolerance, bool insert);
    void apply(juce::AudioBuffer<float>& impulse, double sampleRate) const;
    void response(float time, float* db, int count) const;
    juce::ValueTree save() const;
    static TailMesh load(const juce::ValueTree& tree);
};

}
