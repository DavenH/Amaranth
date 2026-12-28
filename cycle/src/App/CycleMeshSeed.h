#pragma once

#include <array>

#include "CycleEnvelopeDefaults.h"

class MeshLibrary;

namespace CycleMeshSeed {
    struct Envelope {
        int group;
        CycleEnvelopeDefaults::Kind kind;
    };

    const std::array<Envelope, 3>& initialEnvelopes();

    // Fresh application construction only, never post-load default filling.
    bool seedIfEmpty(MeshLibrary& library);
}
