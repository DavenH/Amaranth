#pragma once

#include <functional>

class EnvelopeMesh;
class MorphPositioner;

namespace CycleEnvelopeDefaults {
    enum class Kind { Volume, Pitch, Scratch };

    using PointAppender = std::function<bool(float startTime, float phase, float amplitude, float curve)>;

    bool needsInitialisation(const EnvelopeMesh* mesh);

    // The callback is borrowed for this call only. As in the original recipe,
    // its return value does not alter the remaining points or marker timing.
    bool initialiseIfNeeded(EnvelopeMesh* mesh, Kind kind, const PointAppender& appendPoint);

    // Construct fresh points before publication on the owner's serialized control
    // path. Rasterization, notifications, selection and history belong to callers.
    bool initialiseIfNeeded(EnvelopeMesh* mesh, Kind kind, MorphPositioner& source, float minimumLength);
}
