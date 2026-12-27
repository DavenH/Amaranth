#pragma once

#include <UI/SignalPreview.h>

#include "Processor.h"
#include "TailEnvelope.h"

namespace Effects {

struct TailState {
    TailEnvelope snapshot() const;
    void replace(TailEnvelope shape);
    void publish(Amaranth::SignalPreview images);

    mutable CriticalSection lock;
    TailEnvelope curve;
    Amaranth::SignalPreview preview;
    std::atomic<int> edits {};
    std::atomic<int> revision {};
    std::atomic<bool> visible {};
    bool spectrum {};
};

std::unique_ptr<Component> createTailEditor(Processor& effect, TailState& state);

}
