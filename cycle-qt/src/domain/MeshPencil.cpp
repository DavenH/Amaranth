#include <utility>

#include <Algo/AutoModeller.h>
#include <Curve/Mesh/Vertex.h>
#include <Inter/PencilInteraction.h>

#include "MeshPencil.h"

namespace CycleQt {

MeshPencil::MeshPencil(SessionHistory& history, const Dimensions& dimensions, CommitCreate commitCreate) :
        history      (history)
    ,   dimensions   (dimensions)
    ,   ownedEdits   (std::make_unique<VertexCoordinateEdits>(history))
    ,   edits        (*ownedEdits)
    ,   commitCreate (std::move(commitCreate)) {
}

MeshPencil::MeshPencil(SessionHistory& history, const Dimensions& dimensions, VertexCoordinateEdits& edits,
                     CommitCreate commitCreate) :
        history      (history)
    ,   dimensions   (dimensions)
    ,   edits        (edits)
    ,   commitCreate (std::move(commitCreate)) {
}

MeshPencil::~MeshPencil() {
    abandon();
}

bool MeshPencil::begin(Binding binding, const Vertex2& pointer, PencilInteraction::Action action) {
    if (active() || binding.mesh == nullptr
            || (action != PencilInteraction::Action::Edit && action != PencilInteraction::Action::Create)
            || (action == PencilInteraction::Action::Edit ? !binding.captureTarget : !commitCreate)) {
        return false;
    }
    if (gesture) {
        abandon();
    }
    const bool accepted = action == PencilInteraction::Action::Create ? history.begin(*this) : edits.beginBatch({});
    if (!accepted) {
        return false;
    }
    gesture = Stroke { std::move(binding), action, pointer };
    product.reset();
    return true;
}

void MeshPencil::recordWork(const PencilInteraction::HiddenEditCounts& work) {
    counts.work.interceptVisits += work.interceptVisits;
    counts.work.interpolatedPoints += work.interpolatedPoints;
    counts.work.cornerQueries += work.cornerQueries;
    counts.work.targetVisits += work.targetVisits;
    counts.work.writes += work.writes;
}

std::optional<bool> MeshPencil::apply(const Context& context) {
    const auto result = PencilInteraction::hiddenEdit({ context.prepared.intercepts(), dimensions, gesture->path,
            context.interactionMorph, gesture->pointer, context.viewport, { 0.f, 1.f },
            [this, &context](VertCube* cube, Vertex* vertex) {
        return MeshSelectionGeometry::linkedTargets(cube, vertex, dimensions, context.links);
    } });
    recordWork(result.work);
    if (!result.valid) {
        return std::nullopt;
    }
    if (!result.packet.writes.empty()) {
        if (!edits.adoptApplied(result.packet, gesture->binding.captureTarget)) {
            const bool restored = result.packet.apply(VertexValueBatch::Direction::Inverse);
            jassert(restored);
            return std::nullopt;
        }
        ++counts.adoptions;
    }
    gesture->touched |= result.touched;
    return result.touched;
}

void MeshPencil::publishPath(bool copyCoordinates) {
    auto path = product ? product->path : nullptr;
    if (copyCoordinates) {
        path = PencilPathPresentation::capturePath(gesture->path);
        ++counts.pathCopies;
        counts.copiedPathPoints += gesture->path.size();
    }
    product = std::make_shared<const PencilPathPresentation::State>(
            PencilPathPresentation::State { std::move(path), gesture->pointer });
}

MeshPencil::Movement MeshPencil::update(const Vertex2& pointer, const Context& context) {
    if (!active()) {
        return {};
    }
    const auto previous = gesture->pointer;
    gesture->pointer = pointer;
    const bool appended = PencilInteraction::appendPath(
            gesture->path, previous, pointer, PencilInteraction::defaultSmoothing);
    const auto touched = gesture->action == PencilInteraction::Action::Edit
            ? apply(context) : std::optional<bool>(false);
    if (!touched) {
        return {};
    }
    const bool first = std::exchange(gesture->firstMove, false);
    publishPath(appended);
    return { true, *touched, first };
}

std::optional<MeshPencil::Completion> MeshPencil::finish(const Context& context, bool captureLost) {
    if (!active()) {
        gesture.reset();
        product.reset();
        return std::nullopt;
    }
    if (gesture->action == PencilInteraction::Action::Create) {
        return finishCreate(context, captureLost);
    }
    std::optional<bool> touched = false;
    if (!captureLost) {
        PencilInteraction::appendEndpoint(gesture->path, gesture->pointer);
        touched = apply(context);
    }
    const auto binding = gesture->binding;
    const bool requested = touched && (*touched || (!context.globalEligible && gesture->touched));
    const auto entries = history.operationCounts().entries;
    const bool accepted = touched && edits.commit();
    if (!accepted) {
        edits.abandon(true);
    }
    const bool recorded = history.operationCounts().entries != entries;
    gesture.reset();
    product.reset();
    return Completion { binding, accepted, requested || recorded, requested, recorded };
}

MeshPencil::Completion MeshPencil::finishCreate(const Context& context, bool captureLost) {
    const auto operation = history.operation();
    const auto binding = gesture->binding;
    if (captureLost) {
        history.end(*this);
        gesture.reset();
        product.reset();
        return { binding, true };
    }
    // Keep the exact shared snapshot even if retirement rebinds the source.
    auto prepared = context.prepared;
    const auto morph = context.interactionMorph;
    const auto commit = commitCreate;
    PencilInteraction::appendEndpoint(gesture->path, gesture->pointer);
    if (!modeller) {
        modeller = std::make_unique<AutoModeller>();
    }
    ++counts.fits;
    auto fitted = modeller->modelToPath(gesture->path, 1.f, false);
    const auto entries = history.operationCounts().entries;
    // The commit can destroy this owner or start a successor stroke.
    history.end(*this);
    gesture.reset();
    product.reset();
    if (fitted.size() < 2) {
        return { binding, true };
    }
    const auto& retainedHistory = history;
    const bool accepted = commit(binding, std::move(fitted), std::move(prepared), morph);
    if (!operation.valid()) {
        return { binding, false };
    }
    const bool recorded = accepted && retainedHistory.operationCounts().entries != entries;
    return { binding, accepted, accepted, accepted, recorded, accepted };
}

void MeshPencil::abandon() {
    if (gesture) {
        if (gesture->action == PencilInteraction::Action::Create) {
            history.end(*this);
        } else {
            edits.abandon(true);
        }
    }
    gesture.reset();
    product.reset();
}

bool MeshPencil::active() const {
    return gesture && (gesture->action == PencilInteraction::Action::Create || edits.active());
}

bool MeshPencil::creating() const {
    return gesture && gesture->action == PencilInteraction::Action::Create;
}

void MeshPencil::retire() {
    gesture.reset();
    product.reset();
}

std::shared_ptr<const PencilPathPresentation::State> MeshPencil::publication() const {
    return active() ? product : nullptr;
}

std::optional<VertexCoordinateEdits::Target> MeshPencil::takeReplayedTarget() {
    return edits.takeReplayedTarget();
}

MeshPencil::Counts MeshPencil::operationCounts() const {
    auto result = counts;
    result.edits = edits.operationCounts();
    return result;
}

}
