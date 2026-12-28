#include <optional>
#include <utility>

#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>

#include "VertexScalarContext.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& left, const MeshLibrary::LayerTarget& right) {
    return left.generation == right.generation && left.slot == right.slot
            && left.group == right.group && left.layer == right.layer;
}

bool appendChecked(std::vector<VertexScalarContext::CheckedPoint>& checked, const Mesh& mesh,
                   Vertex* vertex, const VertexScalarContext::IndexLookup& indexOf) {
    const int index = indexOf(vertex);
    if (vertex == nullptr || !juce::isPositiveAndBelow(index, mesh.getNumVerts())
            || mesh.getVerts()[static_cast<std::size_t>(index)] != vertex) {
        return false;
    }
    checked.push_back({ index, vertex });
    return true;
}

std::optional<VertexScalarContext::CheckedCube> captureCube(
        const Mesh& mesh, VertCube* cube, const VertexScalarContext::IndexLookup& vertexIndex,
        const VertexScalarContext::CubeIndexLookup& cubeIndex) {
    const int index = cubeIndex(cube);
    if (cube == nullptr || !juce::isPositiveAndBelow(index, mesh.getNumCubes())
            || mesh.getCubes()[static_cast<std::size_t>(index)] != cube) {
        return std::nullopt;
    }
    VertexScalarContext::CheckedCube result;
    result.index = index;
    result.expected = cube;
    for (std::size_t corner = 0; corner < result.corners.size(); ++corner) {
        auto* vertex = cube->lineVerts[corner];
        const int vertexId = vertexIndex(vertex);
        if (vertex == nullptr || !juce::isPositiveAndBelow(vertexId, mesh.getNumVerts())
                || mesh.getVerts()[static_cast<std::size_t>(vertexId)] != vertex) {
            return std::nullopt;
        }
        result.corners[corner] = { vertexId, vertex };
    }
    return result;
}

bool captureLogical(VertexScalarContext::LogicalSelection& selection, const Mesh& mesh,
                    const VertexScalarContext::IndexLookup& vertexIndex,
                    const VertexScalarContext::CubeIndexLookup& cubeIndex) {
    selection.checked.reserve(selection.logical.size());
    selection.firstOwners.reserve(selection.logical.size());
    selection.gainOwners.reserve(selection.logical.size());
    for (auto* vertex : selection.logical) {
        if (!appendChecked(selection.checked, mesh, vertex, vertexIndex)) {
            return false;
        }
        const int first = cubeIndex && !vertex->owners.isEmpty()
                ? static_cast<int>(selection.owners.size()) : -1;
        selection.firstOwners.push_back(first);
        selection.gainOwners.push_back(first >= 0 ? vertex->owners.getFirst() : nullptr);
        if (!cubeIndex) {
            continue;
        }
        for (auto* owner : vertex->owners) {
            const auto captured = captureCube(mesh, owner, vertexIndex, cubeIndex);
            if (!captured) {
                return false;
            }
            selection.owners.push_back(*captured);
        }
    }
    return true;
}

}

VertexScalarContext::VertexScalarContext(std::shared_ptr<const SourceFacts> source,
        std::shared_ptr<const ScalarTargets> scalar, std::shared_ptr<const LogicalSelection> selection,
        std::optional<Admission> pin) :
        sourceData         (std::move(source))
    ,   scalarData         (std::move(scalar))
    ,   logicalData        (std::move(selection))
    ,   admission          (std::move(pin))
    ,   target             (sourceData->target)
    ,   mesh               (sourceData->mesh)
    ,   logical            (logicalData->logical)
    ,   targets            (scalarData->targets)
    ,   checked            (scalarData->checked)
    ,   logicalChecked     (logicalData->checked)
    ,   owners             (logicalData->owners)
    ,   firstOwners        (logicalData->firstOwners)
    ,   gainOwners         (logicalData->gainOwners)
    ,   collision          (sourceData->collision)
    ,   spec               (sourceData->spec)
    ,   limits             (sourceData->limits)
    ,   wrapsPhase         (sourceData->wrapsPhase)
    ,   hiddenDimensions   (sourceData->hiddenDimensions)
    ,   detail             (sourceData->detail)
    ,   prepare            (sourceData->prepare)
    ,   acceptedValue      (sourceData->acceptedValue)
    ,   valueCompleted     (sourceData->valueCompleted)
    ,   gainValue          (sourceData->gainValue)
    ,   gainEnd            (sourceData->gainEnd)
    ,   guideGraphics      (sourceData->guideGraphics) {
}

VertexScalarContext::Context VertexScalarContext::capture(
        const MeshLibrary::LayerTarget& target, Mesh* mesh,
        const std::vector<Vertex*>& logical, const std::vector<VertexFrame>& targets,
        const IndexLookup& indexOf, VertexPropertySpec spec, const Limits& limits,
        bool wrapsPhase, bool hiddenDimensions,
        std::function<void(bool)> detail, std::function<Preparation(bool)> prepare,
        std::function<void()> acceptedValue, const CubeIndexLookup& cubeIndexOf,
        std::function<Preparation()> gainValue, std::function<Preparation()> gainEnd,
        std::shared_ptr<CollisionDetector> collision, std::function<void()> valueCompleted,
        GraphicRefreshRoute guideGraphics) {
    if (mesh == nullptr || !indexOf || !collision) {
        return {};
    }
    auto source = std::make_shared<SourceFacts>();
    source->target = target;
    source->mesh = mesh;
    source->spec = std::move(spec);
    source->limits = limits;
    source->wrapsPhase = wrapsPhase;
    source->hiddenDimensions = hiddenDimensions;
    source->detail = std::move(detail);
    source->prepare = std::move(prepare);
    source->acceptedValue = std::move(acceptedValue);
    source->valueCompleted = std::move(valueCompleted);
    source->gainValue = std::move(gainValue);
    source->gainEnd = std::move(gainEnd);
    source->guideGraphics = guideGraphics;
    source->collision = std::move(collision);
    auto scalar = std::make_shared<ScalarTargets>();
    scalar->targets = targets;
    scalar->checked.reserve(targets.size());
    for (const auto& frame : targets) {
        if (!appendChecked(scalar->checked, *mesh, frame.vert, indexOf)) {
            return {};
        }
    }
    auto selection = std::make_shared<LogicalSelection>();
    selection->logical = logical;
    if (!captureLogical(*selection, *mesh, indexOf, cubeIndexOf)) {
        return {};
    }
    return Context(new VertexScalarContext(std::move(source), std::move(scalar), std::move(selection)));
}

bool VertexScalarContext::sameBinding(const VertexScalarContext& other) const {
    return mesh == other.mesh && sameTarget(target, other.target);
}

VertexScalarContext::Context VertexScalarContext::composeSelection(const Context& source, const Context& selection) {
    if (!source || !selection || !source->sameBinding(*selection)) {
        return {};
    }
    if (source->logicalData == selection->logicalData) {
        return source;
    }
    return Context(new VertexScalarContext(source->sourceData, source->scalarData,
                                          selection->logicalData, source->admission));
}

VertexScalarContext::Context VertexScalarContext::attach(Context context, const Source& source,
                                                       std::uint64_t epoch) {
    if (context->admission) {
        return context->admission->source.lock() == source.lock() && context->admission->epoch == epoch
                ? std::move(context) : Context {};
    }
    return Context(new VertexScalarContext(context->sourceData, context->scalarData,
                                          context->logicalData, Admission { source, epoch }));
}

bool VertexScalarContext::admitted(MeshLibrary& library) const {
    if (admission) {
        const auto source = admission->source.lock();
        if (!source || !source->admits(admission->epoch)) {
            return false;
        }
    }
    return storageCurrent(library);
}

bool VertexScalarContext::storageCurrent(MeshLibrary& library) const {
    return collision && library.isCurrentEditableMesh(target, mesh);
}

bool VertexScalarSourceSlot::accepts(const VertexScalarContext::Context& context, MeshLibrary& library) const {
    return ownerAlive && current && context && context->admission
            && context->admission->source.lock().get() == this && context->admitted(library);
}

bool VertexScalarSourceSlot::canSelectedCommand(SelectedCommandKind kind,
        const VertexScalarContext::Context& context, MeshLibrary& library) const {
    const auto& command = selectedCommands[selectedCommandIndex(kind)];
    return accepts(context, library) && command && command->available && command->perform && command->available();
}

bool VertexScalarSourceSlot::performSelectedCommand(SelectedCommandKind kind,
        const VertexScalarContext::Context& context, MeshLibrary& library) const {
    if (!canSelectedCommand(kind, context, library)) {
        return false;
    }
    const auto perform = selectedCommands[selectedCommandIndex(kind)]->perform;
    return perform();
}

bool VertexScalarSourceSlot::canEraseSelected(const VertexScalarContext::Context& context, MeshLibrary& library) const {
    return canSelectedCommand(SelectedCommandKind::Erase, context, library);
}

bool VertexScalarSourceSlot::eraseSelected(const VertexScalarContext::Context& context, MeshLibrary& library) const {
    return performSelectedCommand(SelectedCommandKind::Erase, context, library);
}

VertexScalarContextPublisher::PreparedReceipt::PreparedReceipt(
        std::shared_ptr<VertexScalarSourceSlot> source, VertexScalarContext::Context context,
        std::uint64_t epoch) :
        source  (std::move(source))
    ,   context (std::move(context))
    ,   epoch   (epoch) {
}

bool VertexScalarContextPublisher::PreparedReceipt::current() const {
    return VertexScalarContextPublisher::isCurrent(*this);
}

VertexScalarContextPublisher::VertexScalarContextPublisher() :
        source (std::make_shared<VertexScalarSourceSlot>()) {
}

VertexScalarContextPublisher::~VertexScalarContextPublisher() {
    const auto slot = source;
    slot->ownerAlive = false;
    retire();
    slot->observer = {};
}

void VertexScalarContextPublisher::observe(VertexScalarContext::Observer next) {
    const auto slot = source;
    if (next.bindSource) {
        next = next.bindSource(slot);
    }
    if (slot->ownerAlive) {
        slot->observer = std::move(next);
    }
}

void VertexScalarContextPublisher::setSelectedCommand(SelectedCommandKind kind, SelectedCommand command) {
    auto& registered = source->selectedCommands[selectedCommandIndex(kind)];
    jassert(!registered);
    if (source->ownerAlive && !registered) {
        registered = std::move(command);
    }
}

void VertexScalarContextPublisher::setEraseCommand(EraseSelectedCommand command) {
    setSelectedCommand(SelectedCommandKind::Erase, std::move(command));
}

bool VertexScalarContextPublisher::isCurrent(const PreparedReceipt& receipt) {
    return receipt.source && receipt.source->ownerAlive && receipt.source->epoch == receipt.epoch
            && receipt.source->current == receipt.context;
}

VertexScalarContextPublisher::PreparedReceipt VertexScalarContextPublisher::installAttached(
        const std::shared_ptr<VertexScalarSourceSlot>& slot, VertexScalarContext::Context context) {
    if (!slot->ownerAlive || !context) {
        return {};
    }
    slot->current = std::move(context);
    return { slot, slot->current, slot->epoch };
}

VertexScalarContextPublisher::PreparedReceipt VertexScalarContextPublisher::install(
        VertexScalarContext::Context context) {
    const auto slot = source;
    if (!slot->ownerAlive) {
        return {};
    }
    if (!context) {
        retireQuiet();
        return { slot, {}, slot->epoch };
    }
    return installAttached(slot, VertexScalarContext::attach(std::move(context), slot, slot->epoch));
}

void VertexScalarContextPublisher::notifyRetired(const std::shared_ptr<VertexScalarSourceSlot>& slot) {
    const auto retired = std::exchange(slot->retired, {});
    const auto callback = slot->observer.retired;
    if (retired && callback) {
        callback(retired->target);
    }
}

// Own the receipt when a reentrant observer destroys its publisher or caller storage.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool VertexScalarContextPublisher::notifyPrepared(PreparedReceipt receipt) {
    if (!receipt.current()) {
        return false;
    }
    const auto slot = receipt.source;
    notifyRetired(slot);
    if (!receipt.current()) {
        return false;
    }
    const auto callback = slot->observer.prepared;
    if (receipt.context && callback) {
        callback(receipt.context);
    }
    return receipt.current();
}

void VertexScalarContextPublisher::prepare(VertexScalarContext::Context context) {
    if (!context) {
        retire();
        return;
    }
    const auto slot = source;
    const auto prepared = VertexScalarContext::attach(std::move(context), slot, slot->epoch);
    if (!prepared || !slot->ownerAlive) {
        return;
    }
    const PreparedReceipt previous(slot, slot->current, slot->epoch);
    // Ordinary callers retain the original retired-before-new-current phase.
    notifyRetired(slot);
    if (previous.current()) {
        notifyPrepared(installAttached(slot, prepared));
    }
}

void VertexScalarContextPublisher::notify(bool focused) const {
    const auto slot = source;
    const PreparedReceipt previous(slot, slot->current, slot->epoch);
    if (slot->current && slot->retired) {
        // Only quiet installation can expose this combination. Deliver its
        // older cleanup before a reentrant semantic notification observes it.
        notifyRetired(slot);
        if (!previous.current()) {
            return;
        }
    }
    const auto callback = focused ? slot->observer.focused : slot->observer.selectionChanged;
    if (callback) {
        callback(slot->current);
    }
}

void VertexScalarContextPublisher::retireQuiet() {
    accepted.reset();
    ++source->epoch;
    if (source->current && !source->retired) {
        source->retired = std::move(source->current);
    } else {
        // A quiet successor has not been delivered while this cleanup remains
        // pending; keep the oldest observed context and revoke the successor.
        source->current.reset();
    }
}

void VertexScalarContextPublisher::retire() {
    const auto slot = source;
    retireQuiet();
    notifyRetired(slot);
}

std::function<void()> VertexScalarContextPublisher::acceptedFeedback(
        const MeshLibrary::LayerTarget& target, std::function<void()> callback) {
    if (!accepted || !sameTarget(acceptedTarget, target)) {
        accepted = std::make_shared<std::function<void()>>(std::move(callback));
        acceptedTarget = target;
    }
    return [weak = std::weak_ptr<std::function<void()>>(accepted)] {
        if (const auto active = weak.lock()) {
            (*active)();
        }
    };
}

}
