#pragma once

#include <UI/SignalPreview.h>

#include "Processor.h"
#include "TailEnvelope.h"
#include "TailMesh.h"

namespace Effects {

struct TailState {
    TailEnvelope snapshot() const;
    void replace(TailEnvelope shape);
    TailMesh meshSnapshot() const;
    void replaceMesh(TailMesh next);
    void publish(Amaranth::SignalPreview images);

    mutable CriticalSection lock;
    TailEnvelope curve;
    TailMesh mesh;
    Amaranth::SignalPreview preview;
    std::atomic<int> edits {};
    std::atomic<int> revision {};
    std::atomic<bool> visible {};
    std::atomic<bool> audition {};
    bool spectrum {};
};

void drawImpulse(Graphics& g, TailState& tail, Rectangle<float> area, float duration, double rate, bool compact);
std::unique_ptr<Component> createTailMeshEditor(Processor& effect, TailState& state, Component& editor);
std::unique_ptr<Component> createTailEditor(Processor& effect, TailState& state, Component& editor);

}
