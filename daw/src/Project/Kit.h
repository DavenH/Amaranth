#pragma once

#include "Project/Project.h"

namespace Daw {

struct Kit {
    static constexpr int size = 8;
    static constexpr int columns = 16;
    static constexpr int pitches[size] { 36, 38, 39, 42, 46, 41, 37, 82 };
    static constexpr const char* names[size] {
        "Kick", "Snare", "Clap", "Closed hat", "Open hat", "Low tom", "Rim", "Shaker"
    };

    // Each eighth-note pair keeps its endpoints. Clip offsets use source beats.
    static double swingBeat(double beat, int swing) {
        const double phase = std::fmod(beat, .5);
        return beat + juce::jmin(phase, .5 - phase) * (swing - 50) / 50.;
    }

    static int lane(int pitch) {
        for (int i = 0; i < size; ++i) {
            if (pitches[i] == pitch) {
                return i;
            }
        }
        return -1;
    }

    explicit Kit(Tree track) : muted(track["kitMute"]), solo(track["kitSolo"]) {}

    bool silent(int index) const {
        return (muted & (1 << index)) || (solo && !(solo & (1 << index)));
    }

    int muted;
    int solo;
};

}
