#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

#include <App/MeshLibrary.h>

#include "../domain/PointInteractionContext.h"

namespace CycleQt {

class NumericCurveSource;

// Literal model-side input dispatch. The item owns physical capture; each model
// retains its source admission, movement continuation and quiet-finish semantics.
class AuthoredPointInputTarget {
public:
    virtual ~AuthoredPointInputTarget() = default;

    virtual NumericCurveSource* curveSource() const = 0;
    virtual int inputCursor(bool middle) const = 0;
    virtual void inputHover(const PointInteractionContext& context, const NumericCurveSource* viewed) = 0;
    virtual void leave() = 0;
    virtual std::uint64_t inputPress(const PointInteractionContext& context, const NumericCurveSource* viewed) = 0;
    virtual bool inputCaptureCurrent(std::uint64_t token, const NumericCurveSource* viewed) const = 0;
    virtual bool inputMove(const std::optional<PointInteractionContext>& context, std::uint64_t token,
                           const NumericCurveSource* viewed) = 0;
    virtual void inputRelease(const PointInteractionContext& context, std::uint64_t token,
                              const NumericCurveSource* viewed) = 0;
    virtual void inputFinish(std::uint64_t token) = 0;
    // A consumed owner wheel precedes ordinary viewport navigation, including while held.
    virtual bool inputWheel(float, bool, bool, bool) { return false; }

    virtual std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(
            const PointInteractionContext& context) = 0;
    virtual bool viewTargetCurrent(const MeshLibrary::LayerTarget& target) const = 0;
    virtual bool updateView(const PointInteractionContext& context, const MeshLibrary::LayerTarget& target,
                            const std::function<void(Vertex2)>& install) = 0;
    virtual void directViewChanged(const PointInteractionContext& context) = 0;
    virtual void notifyingViewChanged(const PointInteractionContext& context) = 0;
    virtual void inputViewReleased() = 0;
};

}
