#include <utility>

#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Inter/CurveReshapeStrategy.h>

#include "CurveReshapeGesture.h"

namespace CycleQt {

struct CurveReshapeGesture::Lifetime {
    CurveReshapeGesture* owner {};
    std::uint64_t serial {};
};

CurveReshapeGesture::CurveReshapeGesture(SessionHistory& history) :
        history  (history)
    ,   lifetime (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

CurveReshapeGesture::~CurveReshapeGesture() {
    lifetime->owner = nullptr;
    abandon();
}

bool CurveReshapeGesture::begin(Target target, float pointerY) {
    if (active() || !target.resolve || target.resolve() == nullptr || !history.begin(*this)) {
        return false;
    }
    ++lifetime->serial;
    gesture = Gesture { std::move(target), pointerY, pointerY };
    return true;
}

std::optional<CurveReshapeGesture::Update> CurveReshapeGesture::prepareUpdate(float pointerY) {
    if (!gesture) {
        return std::nullopt;
    }
    Update update { nullptr, gesture->startY, gesture->previousY,
                    std::exchange(gesture->firstMove, false), gesture->loweredDetail };
    gesture->previousY = pointerY;
    update.vertex = gesture->target.resolve();
    return update.vertex != nullptr ? std::optional<Update>(update) : std::nullopt;
}

bool CurveReshapeGesture::targetsCurrent(const MovingTargets& moving, Vertex* vertex) {
    for (auto* point : moving.ordered) {
        if (point == nullptr || (point != vertex && (!moving.resolveMoving || moving.resolveMoving(point) != point))) {
            return false;
        }
    }
    return true;
}

std::optional<CurveReshapeStrategy::Frame> CurveReshapeGesture::frame(
        const Rasterization::SnapshotView& snapshot, Vertex* vertex) const {
    return CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(),
            gesture->target.intercept, snapshot.paddingSize(),
            vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]);
}

CurveReshapeGesture::Movement CurveReshapeGesture::update(
        float pointerY, float verticalZoom, const Rasterization::SnapshotView& snapshot, const MovingTargets& moving) {
    const auto update = prepareUpdate(pointerY);
    if (!update || !targetsCurrent(moving, update->vertex)) {
        return {};
    }
    const auto selectedFrame = frame(snapshot, update->vertex);
    if (!selectedFrame) {
        return { true, false, update->firstMove, update->vertex, true, update->loweredDetail };
    }
    gesture->loweredDetail = true;
    return apply(*update, pointerY, verticalZoom, *selectedFrame, moving);
}

CurveReshapeGesture::Movement CurveReshapeGesture::update(
        float pointerY, float verticalZoom, const Rasterization::SnapshotView& snapshot,
        const FrameAccepted& frameAccepted, const juce::CriticalSection* writeGate) {
    const auto held = lifetime;
    const auto serial = held->serial;
    const auto update = prepareUpdate(pointerY);
    if (!update) {
        return {};
    }
    const auto selectedFrame = frame(snapshot, update->vertex);
    if (!selectedFrame) {
        return { true, false, update->firstMove, update->vertex, true, update->loweredDetail };
    }
    gesture->loweredDetail = true;
    const auto accepted = frameAccepted;
    const auto moving = accepted ? accepted(update->vertex) : std::nullopt;
    if (!moving || held->owner == nullptr || held->serial != serial) {
        return {};
    }
    const auto write = [&] {
        auto* owner = held->owner;
        if (owner == nullptr || held->serial != serial || !owner->gesture
                || owner->gesture->target.resolve() != update->vertex || !targetsCurrent(*moving, update->vertex)) {
            return Movement {};
        }
        return owner->apply(*update, pointerY, verticalZoom, *selectedFrame, *moving);
    };
    if (writeGate != nullptr) {
        const juce::ScopedLock lock(*writeGate);
        return write();
    }
    return write();
}

CurveReshapeGesture::Movement CurveReshapeGesture::apply(const Update& update, float pointerY, float verticalZoom,
        const CurveReshapeStrategy::Frame& frame, const MovingTargets& moving) {
    const float delta = CurveReshapeStrategy::sharpnessDelta(update.startY, update.previousY, pointerY,
            frame.controlY, verticalZoom, moving.dragScale, frame.scaleY);
    const auto applied = CurveReshapeStrategy::applyDelta(moving.ordered, delta);
    if (!applied) {
        return {};
    }
    const bool written = !applied->writes.empty();
    if (written) {
        writes += applied->writes.size();
        gesture->changed = true;
        history.markModified();
    }
    return { true, written, update.firstMove, update.vertex, false, true };
}

std::optional<CurveReshapeGesture::Completion> CurveReshapeGesture::finish() {
    const auto held = lifetime;
    const auto serial = held->serial;
    if (!gesture) {
        return std::nullopt;
    }
    Completion completed { gesture->target, gesture->changed, gesture->loweredDetail };
    if (!history.commit(*this, {}) || held->owner == nullptr || held->serial != serial) {
        return std::nullopt;
    }
    ++held->serial;
    gesture.reset();
    return completed;
}

void CurveReshapeGesture::abandon() {
    ++lifetime->serial;
    history.end(*this);
    gesture.reset();
}

const CurveReshapeGesture::Target* CurveReshapeGesture::target() const {
    return gesture ? &gesture->target : nullptr;
}

bool CurveReshapeGesture::changed() const {
    return gesture && gesture->changed;
}

void CurveReshapeGesture::retire() {
    ++lifetime->serial;
    gesture.reset();
}

}
