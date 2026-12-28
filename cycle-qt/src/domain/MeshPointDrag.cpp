#include <algorithm>
#include <unordered_set>
#include <utility>

#include <App/Settings.h>
#include <Curve/Mesh/CollisionDetector.h>

#include "MeshPointDrag.h"

namespace CycleQt {

struct MeshPointDrag::Gesture {
    struct CheckedPoint {
        Vertex* vertex {};
        VertexCoordinateEdits::Target target;
    };

    explicit Gesture(Binding captured) :
            binding   (std::move(captured)) {
    }

    Binding binding;
    Vertex* current {};
    VertCube* cube {};
    VertexCoordinateEdits::Target currentTarget;
    Vertex2 start;
    Vertex2 previous;
    bool requestedPreparation {};
    bool firstMove { true };
    bool pendingCreation {};
    bool creationOrigin {};
    bool loweredDetail {};
    bool ownsBatch {};
    std::vector<VertexFrame> singleXY;
    std::vector<VertexFrame> singleHorz;
    std::vector<VertexFrame> singleAll;
    std::optional<Mesh2DSelection::MovingFrames> retained;
    std::vector<CheckedPoint> checked;
    VertCube::ReductionData reduction;

    Mesh2DSelection::MovingFrames frames() {
        if (retained) {
            return *retained;
        }
        return { singleXY, singleHorz, singleAll };
    }
};

MeshPointDrag::MeshPointDrag(SessionHistory& history, VertexCoordinateEdits& edits, Settings& settings,
        const Dimensions& dimensions, bool envelope) :
        history    (history)
    ,   settings   (settings)
    ,   edits      (edits)
    ,   dimensions (dimensions)
    ,   envelope   (envelope) {
}

MeshPointDrag::~MeshPointDrag() {
    abandon(true);
}

bool MeshPointDrag::begin(Binding binding, Vertex* cachedVertex, VertCube* cachedCube,
                          const Context& context, Origin origin) {
    if (!capture(std::move(binding), cachedVertex, cachedCube, context, origin)) {
        return false;
    }
    if (!preflight() || !prepareFrames(context) || !activate()) {
        gesture.reset();
        return false;
    }
    return true;
}

bool MeshPointDrag::captureRetained(Binding binding, Vertex* cachedVertex, VertCube* cachedCube,
        Mesh2DSelection::MovingFrames frames, const Context& context, Origin origin) {
    if (!capture(std::move(binding), cachedVertex, cachedCube, context, origin)) {
        return false;
    }
    gesture->retained.emplace(frames);
    if (!captureTargets()) {
        gesture.reset();
        return false;
    }
    return true;
}

bool MeshPointDrag::capture(Binding binding, Vertex* cachedVertex, VertCube* cachedCube,
                           const Context& context, Origin origin) {
    if (captured() || binding.mesh == nullptr || !binding.captureTarget || !binding.collision || !context.phaseLimits) {
        return false;
    }
    gesture = std::make_unique<Gesture>(std::move(binding));
    gesture->start = context.world;
    gesture->previous = context.world;
    setCurrent(cachedVertex, cachedCube);
    gesture->pendingCreation = origin != Origin::Selection;
    gesture->creationOrigin = gesture->pendingCreation;
    gesture->requestedPreparation = origin == Origin::Created;
    return true;
}

void MeshPointDrag::setCurrent(Vertex* vertex, VertCube* cube) {
    if (gesture) {
        gesture->current = vertex;
        gesture->cube = cube;
        gesture->currentTarget = vertex != nullptr ? gesture->binding.captureTarget(vertex)
                                                  : VertexCoordinateEdits::Target {};
    }
}

bool MeshPointDrag::prepareFrames(const Context& context) {
    const auto sliding = context.slidingLines ? context.slidingLines(gesture->cube) : std::vector<VertCube*> {};
    Mesh2DSelection::prepareMovingFrames(gesture->frames(), gesture->cube, gesture->current,
            sliding, dimensions, context.interactionMorph, [&](VertCube* cube, Vertex* vertex) {
                return MeshSelectionGeometry::linkedTargets(cube, vertex, dimensions, context.links);
            });
    ++counts.framePreparations;
    return captureTargets();
}

bool MeshPointDrag::captureTargets() {
    gesture->checked.clear();
    std::unordered_set<Vertex*> seen;
    const auto frames = gesture->frames();
    seen.reserve(frames.all.size());
    for (const auto& frame : frames.all) {
        if (seen.insert(frame.vert).second) {
            gesture->checked.push_back({ frame.vert, gesture->binding.captureTarget(frame.vert) });
        }
    }
    return preflight();
}

bool MeshPointDrag::preflight() {
    const auto matches = [&](Vertex* vertex, const VertexCoordinateEdits::Target& target) {
        ++counts.targetPreflights;
        return target.layer == gesture->binding.target.layer && target.index >= 0
                && target.resolve && target.resolve() == vertex;
    };
    if (gesture->current != nullptr && !matches(gesture->current, gesture->currentTarget)) {
        return false;
    }
    return std::all_of(gesture->checked.begin(), gesture->checked.end(), [&](const auto& point) {
        return matches(point.vertex, point.target);
    });
}

bool MeshPointDrag::activate() {
    if (!gesture->ownsBatch) {
        gesture->ownsBatch = edits.beginBatch({});
    }
    return active();
}

bool MeshPointDrag::addCurrent(const Context& context, Vertex*& selectedAdded) {
    const bool selecting = PointListInteraction::selectionButton(context.left, context.right,
            settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
    auto& selected = context.selected;
    auto* vertex = gesture->current;
    const bool pendingCreation = std::exchange(gesture->pendingCreation, false);
    if (!PointListInteraction::selectsDraggedCurrent(pendingCreation, context.selectorEligible, selecting)
            || vertex == nullptr
            || std::find(selected.begin(), selected.end(), vertex) != selected.end()) {
        return true;
    }
    PointListInteraction::applySelection(selected, { PointListInteraction::SelectionDisposition::Add, vertex });
    if (!prepareFrames(context)) {
        selected.pop_back();
        return false;
    }
    selectedAdded = vertex;
    return true;
}

PointListInteraction::Motion MeshPointDrag::motion(const Context& context,
        const PointListInteraction::Drag& drag, juce::Range<float> phaseLimits) const {
    PointListInteraction::MotionFacts facts;
    facts.diff = drag.diff;
    facts.start = gesture->start;
    facts.pointer = context.world;
    facts.grid = context.grid;
    facts.modifiers = context.snapModifiers.value_or(context.keys);
    facts.snap = settings.getGlobalSettingValue(AppSettings::SnapMode) != 0;
    facts.selectedCount = context.selected.size();
    facts.xLimits = phaseLimits;
    facts.yLimits = context.yLimits;
    if (facts.snap && facts.selectedCount == 1) {
        for (const auto& frame : gesture->frames().xy) {
            if (frame.vert == gesture->current) {
                facts.origin = &frame.origin;
                break;
            }
        }
    }
    return PointListInteraction::motion(
            { gesture->current->values[dimensions.x], gesture->current->values[dimensions.y] }, facts);
}

void MeshPointDrag::recordWork(const MeshVertexMovement::Counts& work) {
    counts.movement.frameVisits += work.frameVisits;
    counts.movement.collisionSetups += work.collisionSetups;
    counts.movement.collisionChecks += work.collisionChecks;
    counts.movement.refinementSteps += work.refinementSteps;
    counts.movement.phaseCubeVisits += work.phaseCubeVisits;
}

std::optional<bool> MeshPointDrag::applyMovement(const Context& context, const PointListInteraction::Drag& drag) {
    const auto phaseLimits = context.phaseLimits(gesture->current);
    const auto proposed = motion(context, drag, phaseLimits);
    MeshVertexMovement::Context movement {
        *gesture->binding.mesh, dimensions, gesture->frames(),
        *gesture->binding.collision, context.ownerMorph, gesture->reduction, context.phaseLimits,
        phaseLimits, context.yLimits, context.dimensionCheck, context.is3D, context.wrapsPhase,
        settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1, envelope
    };
    auto applied = MeshVertexMovement::apply(movement, proposed);
    recordWork(applied.work);
    if (!applied.valid) {
        return std::nullopt;
    }
    if (!adoptApplied(applied.packet)) {
        return std::nullopt;
    }
    return applied.prepareLocal;
}

MeshPointDrag::Movement MeshPointDrag::update(const Context& context, const std::function<bool()>& onSelectedAdded) {
    Movement result;
    if (!captured() || (gesture->ownsBatch && !active())) {
        return result;
    }
    if (!context.phaseLimits || !preflight() || !addCurrent(context, result.selectedAdded)) {
        abandon(true);
        return result;
    }
    if (result.selectedAdded != nullptr && onSelectedAdded && !onSelectedAdded()) {
        return result;
    }
    if (!activate()) {
        abandon(true);
        return result;
    }
    const auto drag = PointListInteraction::drag(
            gesture->previous, context.world, context.keys, context.selected.size());
    if (drag.diff.isntNull()) {
        gesture->loweredDetail = drag.lowersDetail;
    }
    if (gesture->current != nullptr && !context.selected.empty()) {
        const auto prepared = applyMovement(context, drag);
        if (!prepared) {
            abandon(true);
            return result;
        }
        result.prepareLocal = *prepared;
    }
    gesture->previous = context.world;
    gesture->requestedPreparation |= result.prepareLocal;
    result.valid = true;
    result.firstMove = std::exchange(gesture->firstMove, false);
    result.loweredDetail = gesture->loweredDetail;
    return result;
}

bool MeshPointDrag::adoptApplied(const VertexValueBatch& packet) {
    if (active()) {
        ++counts.adoptions;
        if (edits.adoptApplied(packet, gesture->binding.captureTarget)) {
            return true;
        }
    }
    const bool restored = packet.apply(VertexValueBatch::Direction::Inverse);
    jassert(restored);
    return false;
}

std::optional<MeshPointDrag::Completion> MeshPointDrag::finish(bool inverse) {
    if (!gesture) {
        return std::nullopt;
    }
    auto binding = gesture->binding;
    const bool requested = gesture->requestedPreparation;
    const bool lowered = gesture->loweredDetail;
    const bool clickOnly = gesture->firstMove;
    const bool creationOrigin = gesture->creationOrigin;
    if (!gesture->ownsBatch) {
        gesture.reset();
        return Completion { std::move(binding), true, false, requested, lowered, false, clickOnly, creationOrigin };
    }
    const auto writes = edits.operationCounts().writes;
    const auto entries = history.operationCounts().entries;
    const bool accepted = inverse ? edits.cancel() : edits.commit();
    if (!accepted) {
        edits.abandon(true);
    }
    gesture.reset();
    const bool recorded = history.operationCounts().entries != entries;
    const bool prepare = accepted && (inverse ? edits.operationCounts().writes != writes : requested || recorded);
    return Completion { std::move(binding), accepted, prepare, requested, lowered,
                        recorded, clickOnly, creationOrigin };
}

void MeshPointDrag::abandon(bool preserveModified) {
    if (gesture) {
        if (gesture->ownsBatch) {
            edits.abandon(preserveModified);
        }
        gesture.reset();
    }
}

bool MeshPointDrag::captured() const { return gesture != nullptr; }
bool MeshPointDrag::active() const { return captured() && gesture->ownsBatch && edits.active(); }
bool MeshPointDrag::creationOrigin() const { return captured() && gesture->creationOrigin; }
const MeshPointDrag::Binding* MeshPointDrag::target() const { return gesture ? &gesture->binding : nullptr; }
Vertex* MeshPointDrag::current() const { return gesture ? gesture->current : nullptr; }

std::optional<VertexCoordinateEdits::Target> MeshPointDrag::takeReplayedTarget() {
    return edits.takeReplayedTarget();
}

MeshPointDrag::Counts MeshPointDrag::operationCounts() const {
    auto result = counts;
    result.edits = edits.operationCounts();
    return result;
}

}
