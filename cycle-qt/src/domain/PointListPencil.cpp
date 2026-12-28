#include <utility>

#include <Algo/AutoModeller.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "PointListPencil.h"

namespace CycleQt {
namespace {

const Dimensions dimensions(Vertex::Phase, Vertex::Amp);

}

struct PointListPencil::Lifetime {
    PointListPencil* owner {};
    std::uint64_t serial {};
};

struct PointListPencil::Capture {
    explicit Capture(PointListPencil& owner) :
            lifetime  (owner.lifetime)
        ,   serial    (lifetime->serial)
        ,   operation (owner.history.operation()) {
    }

    [[nodiscard]] bool current() const {
        return operation.valid() && lifetime->owner != nullptr && lifetime->serial == serial;
    }

    std::shared_ptr<Lifetime> lifetime;
    std::uint64_t serial;
    SessionHistory::Operation operation;
};

struct PointListPencil::Finished {
    Completion completion;
    Vertex* lastInserted {};
};

PointListPencil::PointListPencil(
        SessionHistory& history, VertexCoordinateEdits& edits, PointListMembership& membership) :
        history    (history)
    ,   edits      (edits)
    ,   membership (membership)
    ,   lifetime   (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

PointListPencil::~PointListPencil() {
    lifetime->owner = nullptr;
    abandon();
}

bool PointListPencil::begin(Binding binding, PencilInteraction::Action action, Vertex2 pointer) {
    if (active() || binding.mesh == nullptr || !binding.captureTarget || action == PencilInteraction::Action::Idle) {
        return false;
    }
    if (gesture) {
        abandon();
    }
    const bool accepted = action == PencilInteraction::Action::Create ? history.begin(*this) : edits.beginBatch({});
    if (!accepted) {
        return false;
    }
    ++lifetime->serial;
    gesture = Stroke { std::move(binding), action, pointer };
    product.reset();
    return true;
}

bool PointListPencil::include(const std::vector<PencilInteraction::Edit>& proposals) {
    std::vector<VertexCoordinateEdits::Binding> additions;
    std::vector<Point> points;
    for (const auto& proposal : proposals) {
        if (gesture->slots.find(proposal.vertex) == gesture->slots.end()) {
            auto target = gesture->binding.captureTarget(proposal.index, proposal.vertex);
            additions.push_back({ target, { Vertex::Amp } });
            points.push_back({ std::move(target), proposal.vertex });
        }
    }
    if (additions.empty()) {
        return true;
    }
    if (!edits.includeBatch(std::move(additions))) {
        return false;
    }
    for (auto& point : points) {
        gesture->slots.emplace(point.vertex, gesture->points.size());
        gesture->points.push_back(std::move(point));
    }
    return true;
}

std::optional<VertexCoordinateEdits::Movement> PointListPencil::movement(
        const std::vector<PencilInteraction::Edit>& proposals) const {
    VertexCoordinateEdits::Movement result;
    result.reserve(gesture->points.size());
    for (const auto& point : gesture->points) {
        auto* vertex = point.target.resolve ? point.target.resolve() : nullptr;
        if (vertex == nullptr) {
            return std::nullopt;
        }
        const auto unchanged = VertexValueEdit::prepareAbsolute(
                *vertex, Vertex::Amp, vertex->values[Vertex::Amp], { 0.f, 1.f });
        if (!unchanged) {
            return std::nullopt;
        }
        result.push_back({ *unchanged });
    }
    for (const auto& proposal : proposals) {
        const auto slot = gesture->slots.find(proposal.vertex);
        if (slot == gesture->slots.end()) {
            return std::nullopt;
        }
        result[slot->second][0] = proposal.delta;
    }
    return result;
}

bool PointListPencil::applyEdits() {
    std::size_t visited {};
    const auto proposals = PencilInteraction::editProposals(
            gesture->binding.mesh->getVerts(), dimensions, gesture->path, &visited);
    counts.pointVisits += visited;
    if (proposals.empty()) {
        return true;
    }
    if (!include(proposals)) {
        return false;
    }
    const auto proposed = movement(proposals);
    if (!proposed) {
        return false;
    }
    bool changed {};
    for (const auto& proposal : proposals) {
        changed |= proposal.delta.changed();
    }
    if (!edits.updateBatch(*proposed) && changed) {
        return false;
    }
    gesture->prepareLocal = true;
    return true;
}

void PointListPencil::publishPath(bool copyCoordinates) {
    std::shared_ptr<const PointOverlayPresentation::Points> path = product ? product->path : nullptr;
    if (copyCoordinates) {
        path = PencilPathPresentation::capturePath(gesture->path);
        ++counts.pathCopies;
        counts.copiedPathPoints += gesture->path.size();
    }
    product = std::make_shared<PencilPathPresentation::State>(PencilPathPresentation::State { path, gesture->pointer });
}

PointListPencil::Movement PointListPencil::update(Vertex2 pointer) {
    if (!active() || gesture->completing) {
        return {};
    }
    const auto previous = gesture->pointer;
    gesture->pointer = pointer;
    const bool appended = PencilInteraction::appendPath(
            gesture->path, previous, pointer, PencilInteraction::defaultSmoothing);
    gesture->prepareLocal = false;
    if (gesture->action == PencilInteraction::Action::Edit && !applyEdits()) {
        return {};
    }
    const bool prepare = gesture->prepareLocal;
    const bool first = std::exchange(gesture->firstMove, false);
    publishPath(appended);
    return { true, prepare, first };
}

std::optional<PointListPencil::Finished> PointListPencil::finishCreate(
        bool captureLost, bool publishReplacementPath, const Capture& capture) {
    const auto binding = gesture->binding;
    history.end(*this);
    if (captureLost || gesture->path.size() < 2) {
        return Finished { { binding, true } };
    }
    if (!modeller) {
        modeller = std::make_unique<AutoModeller>();
    }
    ++counts.fits;
    const auto fitted = modeller->modelToPath(gesture->path, 1.f, false);
    if (fitted.size() < 2) {
        return Finished { { binding, true } };
    }
    if (publishReplacementPath) {
        publishPath(true);
    }
    std::vector<std::unique_ptr<Vertex>> points;
    points.reserve(fitted.size());
    for (const auto& point : fitted) {
        auto vertex = std::make_unique<Vertex>(point.x, point.y);
        vertex->values[Vertex::Curve] = point.shp;
        points.push_back(std::move(vertex));
    }
    auto* lastInserted = points.back().get();
    const auto entries = history.operationCounts().entries;
    gesture->committingMembership = true;
    const bool accepted = membership.replaceRange({ binding.target, binding.mesh },
            fitted.front().x, fitted.back().x, std::move(points), [&capture] { return capture.current(); });
    if (!capture.current()) {
        return std::nullopt;
    }
    gesture->committingMembership = false;
    return Finished { { binding, accepted, accepted, accepted, history.operationCounts().entries != entries, accepted },
                      accepted ? lastInserted : nullptr };
}

std::optional<PointListPencil::Completion> PointListPencil::finishEdit(
        bool captureLost, const Capture& capture, const juce::CriticalSection* writeGate) {
    const auto binding = gesture->binding;
    // Active C1 refresh clears Pencil's per-event intent (it never lowers
    // detail). Only this raw endpoint may request another local preparation.
    gesture->prepareLocal = false;
    if (!capture.current()) {
        return std::nullopt;
    }
    const bool applied = captureLost || [&] {
        if (writeGate != nullptr) {
            const juce::ScopedLock lock(*writeGate);
            return applyEdits();
        }
        return applyEdits();
    }();
    const bool releaseIntent = gesture->prepareLocal;
    const auto entries = history.operationCounts().entries;
    const bool accepted = applied && edits.commit();
    if (!capture.current()) {
        return std::nullopt;
    }
    if (!accepted) {
        edits.abandon(true);
    }
    return Completion { binding, accepted, accepted && releaseIntent, releaseIntent,
                        history.operationCounts().entries != entries };
}

std::optional<PointListPencil::Completion> PointListPencil::finish(
        bool captureLost, AfterReplacement afterReplacement, const juce::CriticalSection* writeGate) {
    if (!gesture || gesture->completing) {
        return std::nullopt;
    }
    const auto after = std::move(afterReplacement);
    gesture->completing = true;
    const Capture capture(*this);
    if (!capture.current()) {
        return std::nullopt;
    }
    if (!captureLost) {
        PencilInteraction::appendEndpoint(gesture->path, gesture->pointer);
    }
    std::optional<Completion> result;
    Vertex* lastInserted {};
    if (gesture->action == PencilInteraction::Action::Create) {
        const auto finished = finishCreate(captureLost, bool(after), capture);
        if (finished) {
            result = finished->completion;
            lastInserted = finished->lastInserted;
        }
    } else {
        result = finishEdit(captureLost, capture, writeGate);
    }
    if (!result || !capture.current()) {
        return std::nullopt;
    }
    if (result->membershipChanged && after && (!after(*result, lastInserted) || !capture.current())) {
        return std::nullopt;
    }
    ++capture.lifetime->serial;
    gesture.reset();
    product.reset();
    return result;
}

void PointListPencil::abandon() {
    ++lifetime->serial;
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

void PointListPencil::retire() {
    ++lifetime->serial;
    gesture.reset();
    product.reset();
}

bool PointListPencil::active() const {
    return gesture && (gesture->action == PencilInteraction::Action::Create || edits.active());
}

bool PointListPencil::committingMembership() const {
    return gesture && gesture->committingMembership;
}

const PointListPencil::Binding* PointListPencil::target() const {
    return gesture ? &gesture->binding : nullptr;
}

}
