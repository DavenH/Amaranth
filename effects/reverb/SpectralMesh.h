#pragma once

#include <Automation/ControlBend.h>

namespace Effects {

struct TailMesh {
    static constexpr int octaves = 9;
    static constexpr int maxKeys = 32;
    static constexpr int maxPoints = 64;
    static constexpr float defaultSharpness = 0.45f;
    static constexpr float range = 18.f;
    static constexpr float firstHz = 31.25f;
    static constexpr float gap = 0.0005f;

    struct Pole {
        float time;
        float phase;
        float db {};
        float sharpness = defaultSharpness;
        Amaranth::ControlBend bend;

        bool operator==(const Pole& other) const {
            return time == other.time && phase == other.phase && db == other.db
                    && sharpness == other.sharpness && bend == other.bend;
        }
    };

    using Rail = std::vector<Pole>;

    TailMesh();
    static TailMesh sweep(float start, float end, float width, float gain);
    std::vector<Rail> rails;
    int pair = -1;

    int size() const { return (int) rails.size(); }
    bool fixed(int index) const { return index == 0 || index == size() - 1; }
    bool paired(int index) const { return pair > 0 && (index == pair || index == pair + 1); }
    int key(int band, float time) const;
    Pole at(int band, float time) const;
    int pin(int band, float time);
    void unpin(int band, float time);
    float move(int band, int index, float time, float phase);
    void bend(int band, int index, Amaranth::ControlBend shape);
    int insertPoint(float time, float phase, float db);
    bool removePoint(int index);
    void apply(juce::AudioBuffer<float>& impulse, double sampleRate) const;
    void response(float time, float* db, int count, std::vector<float>& curveScales) const;
    juce::Image map() const;
    juce::ValueTree save() const;
    static TailMesh load(const juce::ValueTree& tree);

private:
    int split(int band, float time);
    bool ordered(int low, int high) const;
};

}
