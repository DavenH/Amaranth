#pragma once

#include "State.h"

namespace Effects {

// Owned by the synthesis worker. Envelope, normalization and partitioning
// always operate on a copy so successive edits cannot accumulate gain.
class TailImpulse {
public:
    void render(AudioBuffer<float>& output, double rate, float seconds, unsigned seed, float highPass,
            const TailDesign (&designs)[2], const TailTiming (&timing)[2], bool linked);

private:
    AudioBuffer<float> noise;
    AudioBuffer<float> filtered;
    std::vector<TailMesh::Rail> rails[2];
    double sampleRate {};
    unsigned variation {};
    float lowCut {};
};

}
