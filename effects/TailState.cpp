#include "TailEditor.h"

namespace Effects {

TailEnvelope TailState::snapshot() const {
    const ScopedLock guard(lock);
    return curve;
}

void TailState::replace(TailEnvelope shape) {
    const ScopedLock guard(lock);
    curve = std::move(shape);
    ++edits;
    ++revision;
}

TailMesh TailState::meshSnapshot() const {
    const ScopedLock guard(lock);
    return mesh;
}

void TailState::replaceMesh(TailMesh next) {
    const ScopedLock guard(lock);
    mesh = std::move(next);
    ++edits;
    ++revision;
}

void TailState::publish(Amaranth::SignalPreview images) {
    const ScopedLock guard(lock);
    preview = std::move(images);
    ++revision;
}

}
