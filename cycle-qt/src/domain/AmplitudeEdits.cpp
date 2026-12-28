#include <utility>

#include <Curve/Mesh/Vertex.h>

#include "AmplitudeEdits.h"

namespace CycleQt {

AmplitudeEdits::AmplitudeEdits(SessionHistory& history) : edits(history) {
}

bool AmplitudeEdits::begin(Target candidate) {
    if (!edits.begin(candidate, { Vertex::Amp })) {
        return false;
    }
    target = std::move(candidate);
    return true;
}

bool AmplitudeEdits::update(float amplitude) {
    if (!edits.active() || !target) {
        return false;
    }
    const auto* vertex = target->resolve();
    if (vertex == nullptr) {
        return false;
    }
    const auto movement = VertexValueEdit::prepareAbsolute(*vertex, Vertex::Amp, amplitude, { 0.f, 1.f });
    ++preparations;
    return movement && edits.update({ *movement });
}

AmplitudeEdits::Counts AmplitudeEdits::operationCounts() const {
    return { preparations, edits.operationCounts().writes };
}

}
