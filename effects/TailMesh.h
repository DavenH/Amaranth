#pragma once

#include <JuceHeader.h>

namespace Effects {

struct TailMesh {
    static constexpr int octaves = 9;
    static constexpr int maxSlices = 16;
    static constexpr int maxPoints = 64;
    static constexpr float defaultSharpness = 0.45f;
    static constexpr float range = 18.f;
    static constexpr float firstHz = 31.25f;

    struct Pole {
        float phase;
        float db {};
        float sharpness = defaultSharpness;

        bool operator==(const Pole& other) const {
            return phase == other.phase && db == other.db && sharpness == other.sharpness;
        }
    };

    struct Slice {
        float time;
        std::vector<Pole> points;

        bool operator==(const Slice& other) const {
            return time == other.time && points == other.points;
        }
    };

    TailMesh();
    std::vector<Slice> slices;

    int selectOrInsert(float time, float tolerance, bool insert);
    int insertPoint(int slice, float phase, float db);
    bool removePoint(int index);
    void apply(juce::AudioBuffer<float>& impulse, double sampleRate) const;
    void response(float time, float* db, int count, std::vector<float>& curveScales) const;
    juce::ValueTree save() const;
    static TailMesh load(const juce::ValueTree& tree);
};

}
