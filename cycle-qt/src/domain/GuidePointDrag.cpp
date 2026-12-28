#include <utility>

#include <App/Settings.h>
#include <Curve/Mesh/Vertex.h>
#include <Util/CycleEnums.h>

#include "GuidePointDrag.h"

namespace CycleQt {

GuidePointDrag::GuidePointDrag(SessionHistory& history, VertexCoordinateEdits& edits, Settings& settings) :
        history  (history)
    ,   edits    (edits)
    ,   settings (settings) {
}

GuidePointDrag::~GuidePointDrag() {
    abandon(true);
}

bool GuidePointDrag::begin(Binding binding, Point pressed, const Context& context) {
    if (active() || pressed.vertex == nullptr || pressed.index < 0 || !binding.captureTarget || !binding.phaseLimits) {
        return false;
    }
    const auto target = binding.captureTarget(pressed.index, pressed.vertex);
    if (!edits.begin(target, { Vertex::Phase, Vertex::Amp })) {
        return false;
    }
    gesture = Gesture { std::move(binding), pressed, pressed, target, target, context.world, context.world,
                        { pressed.vertex->values[Vertex::Phase], pressed.vertex->values[Vertex::Amp] } };
    return true;
}

void GuidePointDrag::setCurrent(Point point) {
    if (gesture) {
        gesture->current = point;
        gesture->currentTarget = gesture->binding.captureTarget(point.index, point.vertex);
    }
}

bool GuidePointDrag::updateMovingTarget(Context& context, const std::function<void(Point)>& onSelectedAdded,
                                        std::optional<Point>& selectedAdded) {
    const bool selectionButton = PointListInteraction::selectionButton(context.left, context.right,
            settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
    if (selectionButton && gesture->current.vertex != nullptr && !context.currentSelected) {
        if (!onSelectedAdded) {
            return false;
        }
        selectedAdded = gesture->current;
        onSelectedAdded(*selectedAdded);
        ++context.selectedCount;
        context.currentSelected = true;
        const bool sameMovingTarget = gesture->moving.vertex == gesture->current.vertex
                && gesture->moving.index == gesture->current.index;
        gesture->moving = gesture->current;
        gesture->movingTarget = gesture->currentTarget;
        auto* vertex = gesture->moving.vertex;
        gesture->origin = { vertex->values[Vertex::Phase], vertex->values[Vertex::Amp] };
        // Re-adding after A refreshes the frame origin, not the gesture's inverse.
        if (sameMovingTarget) {
            return true;
        }
        edits.abandon();
        return edits.begin(gesture->movingTarget, { Vertex::Phase, Vertex::Amp });
    }
    return true;
}

PointListInteraction::MotionFacts GuidePointDrag::motionFacts(const Context& context, Vertex* vertex,
        const PointListInteraction::Drag& movement) const {
    PointListInteraction::MotionFacts facts;
    facts.diff = movement.diff;
    facts.start = gesture->start;
    facts.pointer = context.world;
    facts.origin = gesture->moving.vertex == vertex ? &gesture->origin : nullptr;
    facts.grid = context.grid;
    facts.modifiers = context.keys;
    facts.snap = settings.getGlobalSettingValue(AppSettings::SnapMode) != 0;
    facts.selectedCount = context.selectedCount;
    facts.xLimits = gesture->binding.phaseLimits(vertex, context.keys.alt && context.selectedCount == 1, context.xMaximum);
    return facts;
}

std::optional<GuidePointDrag::Proposal> GuidePointDrag::propose(const Context& context) {
    auto* vertex = gesture->currentTarget.resolve ? gesture->currentTarget.resolve() : nullptr;
    if (vertex == nullptr || context.selectedCount == 0) {
        return std::nullopt;
    }
    const auto movement = PointListInteraction::drag(
            gesture->previous, context.world, context.keys, context.selectedCount);
    const auto facts = motionFacts(context, vertex, movement);
    const auto proposed = PointListInteraction::motion(
            { vertex->values[Vertex::Phase], vertex->values[Vertex::Amp] }, facts);
    auto* moving = gesture->movingTarget.resolve ? gesture->movingTarget.resolve() : nullptr;
    if (moving == nullptr) {
        return std::nullopt;
    }
    const auto limits = context.keys.alt && context.selectedCount == 1 && moving != vertex
            ? gesture->binding.phaseLimits(moving, true, context.xMaximum) : facts.xLimits;
    const auto deltas = PointListInteraction::translation(
            *moving, Vertex::Phase, Vertex::Amp, proposed.limitedDiff, limits, { 0.f, 1.f });
    if (!deltas) {
        return std::nullopt;
    }
    return Proposal { movement.lowersDetail, proposed, *deltas };
}

GuidePointDrag::Movement GuidePointDrag::update(const Context& context,
                                               const std::function<void(Point)>& onSelectedAdded) {
    Movement result;
    if (!active()) {
        return result;
    }
    auto input = context;
    if (!updateMovingTarget(input, onSelectedAdded, result.selectedAdded)) {
        return result;
    }
    const auto proposal = propose(input);
    if (!proposal) {
        return result;
    }
    const bool written = edits.update({ proposal->deltas[0], proposal->deltas[1] });
    result.prepareLocal = proposal->motion.candidateChanged || written;
    gesture->previous = input.world;
    gesture->requestedPreparation |= result.prepareLocal;
    gesture->loweredDetail |= proposal->lowersDetail;
    result.valid = true;
    result.firstMove = std::exchange(gesture->firstMove, false);
    result.loweredDetail = gesture->loweredDetail;
    return result;
}

std::optional<GuidePointDrag::Completion> GuidePointDrag::finish(bool inverse) {
    if (!gesture) {
        return std::nullopt;
    }
    const auto captured = *gesture;
    const auto writes = edits.operationCounts().writes;
    const auto entries = history.operationCounts().entries;
    const bool accepted = inverse ? edits.cancel() : edits.commit();
    if (!accepted) {
        edits.abandon(true);
    }
    gesture.reset();
    const bool prepare = accepted && (inverse
            ? edits.operationCounts().writes != writes : captured.requestedPreparation);
    return Completion { captured.binding, accepted, prepare, captured.requestedPreparation,
                        captured.loweredDetail, history.operationCounts().entries != entries, captured.firstMove };
}

void GuidePointDrag::abandon(bool preserveModified) {
    if (gesture) {
        edits.abandon(preserveModified);
        gesture.reset();
    }
}

const GuidePointDrag::Binding* GuidePointDrag::target() const {
    return gesture ? &gesture->binding : nullptr;
}

GuidePointDrag::Point GuidePointDrag::moving() const { return gesture ? gesture->moving : Point {}; }
GuidePointDrag::Point GuidePointDrag::current() const { return gesture ? gesture->current : Point {}; }

}
