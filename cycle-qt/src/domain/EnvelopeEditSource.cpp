#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Inter/CurveReshapeStrategy.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/MorphPositioner.h>
#include <Util/CycleEnums.h>

#include "EnvelopeEditSource.h"
#include "MeshSelectionView.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& first, const MeshLibrary::LayerTarget& second) {
    return first.generation == second.generation && first.slot == second.slot
            && first.group == second.group && first.layer == second.layer;
}

bool preparedStatus(EnvelopeGraphicSource::Status status) {
    return status == EnvelopeGraphicSource::Status::Ready || status == EnvelopeGraphicSource::Status::Empty;
}

}

struct EnvelopeEditSource::Lifetime {
    EnvelopeEditSource* owner {};
    std::uint64_t serial {};
    std::uint64_t epoch {};
};

EnvelopeEditSource::EnvelopeEditSource(SingletonRepo& repo, PreparedMeshSelection& selection,
        MeshSelectionView& view, const Dimensions& dimensions, std::function<void()> quietSelectionCoordinates,
        std::function<bool(const MeshLibrary::LayerTarget&)> persistentAccepted) :
        library          (repo.get<MeshLibrary>("MeshLibrary"))
    ,   settings         (repo.get<Settings>("Settings"))
    ,   selection        (selection)
    ,   view             (view)
    ,   dimensions       (dimensions)
    ,   positioner       (repo.getMorphPosition())
    ,   graphics         (repo)
    ,   paintCoordinates (std::move(quietSelectionCoordinates))
    ,   accepted         (std::move(persistentAccepted))
    ,   lifetime         (std::make_shared<Lifetime>())
    ,   collision        (std::make_shared<CollisionDetector>(nullptr, CollisionDetector::Key)) {
    lifetime->owner = this;
}

EnvelopeEditSource::~EnvelopeEditSource() {
    lifetime->owner = nullptr;
    scalar.retire();
}

bool EnvelopeEditSource::current(const std::shared_ptr<Lifetime>& lifetime, std::uint64_t serial) {
    return lifetime->owner != nullptr && lifetime->serial == serial;
}

bool EnvelopeEditSource::bound() const {
    return selection.mesh() != nullptr && selection.target().group == graphics.currentGroup()
            && library.isCurrentLayerTarget(selection.target()) && graphics.isBoundTo(selection.mesh());
}

bool EnvelopeEditSource::admitted() const {
    return ready && bound();
}

bool EnvelopeEditSource::checked(const MeshLibrary::LayerTarget& target, Mesh* expected) const {
    return sameTarget(target, selection.target()) && expected == selection.mesh() && bound();
}

bool EnvelopeEditSource::beginTopology(const MeshLibrary::LayerTarget& target, Mesh* expected) {
    if (!checked(target, expected)) {
        return false;
    }
    const auto held = lifetime;
    const auto serial = ++held->serial;
    ++held->epoch;
    scalar.retire();
    return current(held, serial) && checked(target, expected);
}

bool EnvelopeEditSource::pruneTopology(const MeshLibrary::LayerTarget& target, Mesh* expected) {
    ++counts.targetLookups;
    if (expected == nullptr || !library.isLayerTarget(target)
            || library.getMesh(target.group, target.layer) != expected) {
        return false;
    }
    auto* envelope = dynamic_cast<EnvelopeMesh*>(expected);
    return envelope != nullptr && EnvelopeMarkerEditing::pruneMissingCubes(*envelope, &counts.topology);
}

VertexScalarContext::Preparation EnvelopeEditSource::prepareTopology(
        const MeshLibrary::LayerTarget& target, Mesh* expected) {
    if (!checked(target, expected)) {
        return {};
    }
    auto* rasterizer = graphics.envelopeRasterizer(target.group);
    auto* envelope = dynamic_cast<EnvelopeMesh*>(expected);
    if (rasterizer == nullptr || envelope == nullptr) {
        return {};
    }
    rasterizer->calcIntercepts();
    ++counts.interceptCalculations;
    rasterizer->evaluateLoopSustainIndices();
    ++counts.markerEvaluations;
    readIndices();
    const auto snapshot = rasterizer->snapshotView();
    if (EnvelopeMarkerEditing::pruneLateLoopCubes(*envelope, snapshot.intercepts(),
            markerState.sustainIndex, EnvRasterizer::loopMinSizeIcpts, &counts.topology)) {
        rasterizer->evaluateLoopSustainIndices();
        ++counts.markerEvaluations;
    }
    return prepare(target, expected, true);
}

bool EnvelopeEditSource::cubeAdmitted(const MeshLibrary::LayerTarget& target, Mesh* expected, VertCube* cube) const {
    if (!checked(target, expected)) {
        return false;
    }
    const int index = selection.cubeIndexOf(cube);
    return cube == nullptr || (juce::isPositiveAndBelow(index, expected->getNumCubes())
            && expected->getCubes()[static_cast<std::size_t>(index)] == cube);
}

std::function<Vertex*()> EnvelopeEditSource::vertexResolver(
        const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex) {
    const auto epoch = lifetime->epoch;
    const int index = selection.indexOf(vertex);
    const std::weak_ptr<Lifetime> weak = lifetime;
    return [weak, epoch, target, expected, vertex, index]() -> Vertex* {
        const auto held = weak.lock();
        if (!held || held->owner == nullptr || held->epoch != epoch || !held->owner->checked(target, expected)) {
            return nullptr;
        }
        auto& owner = *held->owner;
        ++owner.counts.targetLookups;
        return index >= 0 ? owner.library.resolveVertexTarget(target, index, vertex) : nullptr;
    };
}

Vertex* EnvelopeEditSource::resolveVertex(const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex) {
    if (!checked(target, expected)) {
        return nullptr;
    }
    ++counts.targetLookups;
    const int index = selection.indexOf(vertex);
    return index >= 0 ? library.resolveVertexTarget(target, index, vertex) : nullptr;
}

VertexCoordinateEdits::Target EnvelopeEditSource::coordinateTarget(
        const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex) {
    const int index = selection.indexOf(vertex);
    if (index < 0 || !checked(target, expected)) {
        return {};
    }
    const std::weak_ptr<Lifetime> weak = lifetime;
    return { [weak, target, vertex, index]() -> Vertex* {
        const auto held = weak.lock();
        if (!held || held->owner == nullptr) {
            return nullptr;
        }
        // Recorded storage survives display/source epochs; the library alone
        // admits the captured generation, slot and vertex during replay.
        auto& owner = *held->owner;
        ++owner.counts.targetLookups;
        return owner.library.resolveVertexTarget(target, index, vertex);
    }, target.layer, index, true, target };
}

MeshPointDrag::Binding EnvelopeEditSource::dragBinding() {
    const auto target = selection.target();
    auto* expected = selection.mesh();
    return { target, expected, [this, target, expected](Vertex* vertex) {
        return coordinateTarget(target, expected, vertex);
    }, collision };
}

MeshPencil::Binding EnvelopeEditSource::pencilBinding() {
    const auto target = selection.target();
    auto* expected = selection.mesh();
    return { target, expected, [this, target, expected](Vertex* vertex) {
        return coordinateTarget(target, expected, vertex);
    } };
}

MeshPencil::Context EnvelopeEditSource::pencilContext(const PointInteractionContext& context) const {
    return { prepared.snapshot, interactionMorph(),
             { context.bounds, context.zoom, context.bounds.width, context.bounds.height },
             links(), graphics.isCurrentActive() };
}

MeshPointDrag::Context EnvelopeEditSource::dragContext(const PointInteractionContext& context, Vertex2 world) {
    const auto& pointer = context.pointer;
    auto& selected = library.getSelectedByType(selection.target().group);
    return { world, { context.minorX, context.minorY },
             { pointer.modifiers.isCommandDown(), pointer.modifiers.isShiftDown(), pointer.modifiers.isAltDown() },
             pointer.leftButtonDown, pointer.rightButtonDown, selected, interactionMorph(),
             positioner.getMorphPosition(), links(), [this, &context](Vertex* vertex) {
        return phaseLimits(vertex, context.pointer.modifiers.isAltDown(), context.zoom.xMaximum);
    }, false, [this](VertCube* cube) {
        return EnvelopePointConstraints::slidingLines(cube, prepared.snapshot.intercepts(),
                { markerState.loopIndex, markerState.sustainIndex }, &counts.constraints);
    } };
}

juce::Range<float> EnvelopeEditSource::phaseLimits(Vertex* vertex, bool alt, float xMaximum) {
    const juce::Range<float> base(0.f, juce::MathConstants<float>::sqrt2);
    const auto& intercepts = prepared.snapshot.intercepts();
    const auto inherited = alt && library.getSelectedByType(selection.target().group).size() == 1
            ? MeshSelectionGeometry::adjacentPhaseLimits(vertex, intercepts, Vertex::Phase, xMaximum, base) : base;
    return EnvelopePointConstraints::phaseLimits(vertex, intercepts,
            { markerState.loopIndex, markerState.sustainIndex }, base, inherited, &counts.constraints);
}

std::optional<SelectionGesture::HandleCapture> EnvelopeEditSource::captureSelection(
        const MeshLibrary::LayerTarget& target, Mesh* expected) {
    if (!checked(target, expected)) {
        return std::nullopt;
    }
    SelectionGesture::HandleCapture result;
    result.frames = selection.frames();
    VertCube::ReductionData reduction;
    result.pivots = Mesh2DSelection::selectionPivots(library.getSelectedByType(target.group), dimensions,
            positioner.getMorphPosition(), false, true, reduction);
    result.captureTarget = [this, target, expected](Vertex* vertex) {
        return coordinateTarget(target, expected, vertex);
    };
    result.write = [this, target, expected](std::vector<VertexFrame>& frames,
            const SelectionTransform::Frame& transform, const SelectionGesture::Context& context) {
        if (!checked(target, expected)) {
            return MeshSelectionTransform::Result {};
        }
        MeshSelectionTransform::Context edit { dimensions, frames, *collision,
            [this, &context](Vertex* vertex, const Vertex2&) {
                return phaseLimits(vertex, context.alt, context.viewport.zoom.xMaximum);
            }, { 0.f, juce::MathConstants<float>::sqrt2 }, { 0.f, 1.f },
            settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1 };
        return MeshSelectionTransform::apply(edit, transform);
    };
    return result;
}

SelectionGesture::Binding EnvelopeEditSource::selectionBinding() {
    const auto target = selection.target();
    auto* expected = selection.mesh();
    return { target, expected,
        [this, target, expected](const SelectionGesture::Context& context, juce::Rectangle<int> bounds) {
            if (!checked(target, expected)) {
                return std::vector<MeshSelectionGeometry::VertexMatch> {};
            }
            return Mesh2DSelection::interceptsInBox(prepared.snapshot.intercepts(), interactionMorph(),
                    context.viewport, bounds, [this](Vertex* vertex) { return selection.indexOf(vertex); },
                    { [this](VertCube* cube) { return selection.cubeIndexOf(cube) >= 0; },
                      [this](Vertex* vertex) { return selection.indexOf(vertex) >= 0; } });
        }, [this, target, expected] { return captureSelection(target, expected); }
    };
}

bool EnvelopeEditSource::readLatestPrepared() {
    if (!admitted()) {
        return false;
    }
    const auto next = graphics.preparedCurrent(prepared.duration);
    if (!preparedStatus(next.status) || !sameTarget(next.target, selection.target())
            || &next.snapshot.intercepts() == &prepared.snapshot.intercepts()) {
        return false;
    }
    prepared = next;
    readIndices();
    return true;
}

std::optional<CurveReshapeGesture::MovingTargets> EnvelopeEditSource::reshapeTargets(
        const CurveReshapeGesture::Target& target, VertCube* cube,
        const PointInteractionContext& context, const Vertex2& world) {
    auto* vertex = target.resolve();
    if (vertex == nullptr || !cubeAdmitted(target.binding, target.mesh, cube)
            || (cube != nullptr && !vertex->owners.contains(cube))) {
        return std::nullopt;
    }
    const auto linking = links();
    const auto targets = MeshSelectionGeometry::linkedTargets(cube, vertex, dimensions, linking);
    const MeshSelectionGeometry::Viewport viewport { context.bounds, context.zoom,
                                                    context.bounds.width, context.bounds.height };
    const auto morph = interactionMorph();
    const auto scale = CurveReshapeStrategy::movementScale(cube,
            { dimensions, world, morph, viewport,
              [this](int dimension) { return positioner.getValue(dimension); },
              [linking](int dimension) {
        return dimension == Vertex::Time ? linking.time : dimension == Vertex::Red ? linking.red : linking.blue;
    } });
    return CurveReshapeGesture::MovingTargets { targets, scale, [this, target](Vertex* point) {
        return resolveVertex(target.binding, target.mesh, point);
    } };
}

bool EnvelopeEditSource::selectedAdmitted() {
    for (auto* vertex : library.getSelectedByType(selection.target().group)) {
        ++counts.targetLookups;
        if (library.resolveVertexTarget(selection.target(), selection.indexOf(vertex), vertex) != vertex) {
            return false;
        }
    }
    return true;
}

MeshSelectionGeometry::Links EnvelopeEditSource::links() const {
    return { settings.getGlobalSettingValue(AppSettings::LinkYellow) != 0,
             settings.getGlobalSettingValue(AppSettings::LinkRed) != 0,
             settings.getGlobalSettingValue(AppSettings::LinkBlue) != 0 };
}

MorphPosition EnvelopeEditSource::interactionMorph() const {
    return Mesh2DSelection::interactionMorph(positioner, true, false, {});
}

bool EnvelopeEditSource::accepts(const EnvelopeGraphicSource::Publication& publication) const {
    return preparedStatus(publication.status) && publication.group == graphics.currentGroup()
            && juce::isPositiveAndBelow(publication.group, library.getNumGroups())
            && publication.layer == library.getCurrentIndex(publication.group)
            && publication.target.group == publication.group && publication.target.layer == publication.layer
            && library.isCurrentLayerTarget(publication.target)
            && graphics.isBoundTo(library.getCurrentMesh(publication.group));
}

void EnvelopeEditSource::adoptPrepared(const EnvelopeGraphicSource::Publication& publication) {
    ++lifetime->serial;
    prepared = publication;
    ready = true;
    readIndices();
}

void EnvelopeEditSource::invalidate() {
    ++lifetime->serial;
    ready = false;
    view.beginPointer();
}

void EnvelopeEditSource::retire() {
    ++lifetime->serial;
    ++lifetime->epoch;
    ready = false;
    // Cached cube borrows belong to the retired storage binding.
    collision = std::make_shared<CollisionDetector>(nullptr, CollisionDetector::Key);
    scalar.retire();
}

void EnvelopeEditSource::readIndices() {
    if (auto* rasterizer = graphics.envelopeRasterizer(selection.target().group)) {
        rasterizer->getIndices(markerState.loopIndex, markerState.sustainIndex);
    } else {
        markerState.loopIndex = -1;
        markerState.sustainIndex = -1;
    }
}

Rasterization::SamplerView EnvelopeEditSource::sampler() const {
    return graphics.samplerCurrent();
}

PointListInteraction::Effects EnvelopeEditSource::effects(PointListInteraction::Phase phase, bool changed,
                                                         bool firstMove, bool loweredDetail) const {
    return PointListInteraction::effects(phase,
            { changed, firstMove, loweredDetail,
              settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0,
              graphics.isCurrentActive(), true, false });
}

void EnvelopeEditSource::detail(bool reduced) {
    if (bound()) {
        graphics.setParameterDetail(reduced);
    }
}

VertexScalarContext::Preparation EnvelopeEditSource::prepare(
        const MeshLibrary::LayerTarget& target, Mesh* expected, bool globalRefresh) {
    if (!checked(target, expected)) {
        return {};
    }
    ++lifetime->serial;
    ready = false;
    const auto held = lifetime;
    const auto serial = held->serial;
    auto source = graphics;
    const auto duration = prepared.duration;
    ++counts.localPreparations;
    const auto result = source.prepareBoundEdit(expected, duration);
    if (!current(held, serial) || !checked(target, expected)) {
        return {};
    }
    if (preparedStatus(result.status)) {
        prepared = result;
        ready = true;
    }
    readIndices();
    return { preparedStatus(result.status), globalRefresh };
}

EnvelopeMarkerEditing::Sync EnvelopeEditSource::completeValue(
        const MeshLibrary::LayerTarget& target, Mesh* expected, VertexValueBatch* applied) {
    if (!checked(target, expected) || !selectedAdmitted()) {
        return {};
    }
    auto* envelope = dynamic_cast<EnvelopeMesh*>(expected);
    auto* rasterizer = graphics.envelopeRasterizer(target.group);
    if (envelope == nullptr || rasterizer == nullptr) {
        return {};
    }
    const auto& hit = selection.current();
    if (hit.vertex != nullptr) {
        ++counts.targetLookups;
        if (library.resolveVertexTarget(target, selection.indexOf(hit.vertex), hit.vertex) != hit.vertex) {
            return {};
        }
    }
    if (!cubeAdmitted(target, expected, hit.cube)) {
        return {};
    }
    const auto direction = EnvelopeMarkerEditing::implicitDirection(*envelope,
            library.getSelectedByType(target.group), hit.vertex, hit.cube);
    if (!direction.synchronize) {
        return {};
    }
    int loop;
    int sustain;
    rasterizer->getIndices(loop, sustain);
    const auto snapshot = rasterizer->snapshotView();
    const auto synced = EnvelopeMarkerEditing::synchronize(
            snapshot.intercepts(), { loop, sustain }, direction.movingLoop, applied);
    counts.markerWrites += synced.scalarWrites;
    if (synced.scalarChanged && paintCoordinates) {
        // Original frames/box precede synchronization; only live paint follows it.
        paintCoordinates();
    }
    return synced;
}

EnvelopeMarkerEditing::SelectionFacts EnvelopeEditSource::captureMarkerSelection(std::vector<VertCube*>& owners) {
    owners.clear();
    if (!admitted()) {
        return {};
    }
    const auto facts = EnvelopeMarkerEditing::selectionFacts(library.getSelectedByType(selection.target().group));
    if (facts.ownerCount > 0) {
        owners.assign(facts.owners, facts.owners + facts.ownerCount);
        counts.markerSelectionOwnerCopies += facts.ownerCount;
    }
    return { facts.vertexCount, owners.data(), owners.size() };
}

EnvelopeEditSource::Completion EnvelopeEditSource::finishMarkers(const MeshLibrary::LayerTarget& target, Mesh* expected,
        std::optional<EnvelopeMarkerEditing::SelectionFacts> selected) {
    if (!admitted() || !checked(target, expected)) {
        return {};
    }
    Completion result { true };
    auto* rasterizer = graphics.envelopeRasterizer(target.group);
    auto* envelope = dynamic_cast<EnvelopeMesh*>(expected);
    if (rasterizer != nullptr && envelope != nullptr) {
        if (settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) == 0) {
            rasterizer->calcIntercepts();
            ++counts.interceptCalculations;
            rasterizer->evaluateLoopSustainIndices();
            ++counts.markerEvaluations;
            result.prepared = true;
        }
        readIndices();
        const auto snapshot = rasterizer->snapshotView();
        const Rasterization::EnvelopeMarkerResult effective { markerState.loopIndex, markerState.sustainIndex };
        const auto facts = selected
                ? EnvelopeMarkerEditing::inspectAndRepairSelection(*envelope, snapshot.intercepts(), *selected,
                        effective, EnvRasterizer::loopMinSizeIcpts)
                : EnvelopeMarkerEditing::inspectAndRepairSelection(*envelope, snapshot.intercepts(),
                        library.getSelectedByType(target.group), effective, EnvRasterizer::loopMinSizeIcpts);
        if (facts.reevaluateRequested) {
            rasterizer->evaluateLoopSustainIndices();
            ++counts.markerEvaluations;
            result.prepared = true;
        }
        readIndices();
        markerState.loopApplicable = facts.loopApplicable;
        markerState.loopSelected = facts.loopSelected;
        markerState.sustainSelected = facts.sustainSelected;
    }
    if (result.prepared) {
        ready = false;
    }
    return result;
}

EnvelopeEditSource::Completion EnvelopeEditSource::toggle(
        const MeshLibrary::LayerTarget& target, Mesh* expected, EnvelopeMarkerEditing::Marker marker) {
    if (!admitted() || !checked(target, expected) || !selectedAdmitted()) {
        return {};
    }
    const auto held = lifetime;
    const auto serial = ++held->serial;
    auto* rasterizer = graphics.envelopeRasterizer(target.group);
    auto* envelope = dynamic_cast<EnvelopeMesh*>(expected);
    const auto toggled = EnvelopeMarkerEditing::toggleMembership(envelope, prepared.snapshot.intercepts(),
            library.getSelectedByType(target.group), marker,
            settings.getGlobalSettingValue(AppSettings::DrawWave) != 0);
    Completion result { true, false, false, false, toggled.rejection };
    if (!toggled || rasterizer == nullptr) {
        return result;
    }
    rasterizer->evaluateLoopSustainIndices();
    ++counts.markerEvaluations;
    readIndices();
    const auto synced = EnvelopeMarkerEditing::synchronize(
            prepared.snapshot.intercepts(), { markerState.loopIndex, markerState.sustainIndex }, true);
    counts.markerWrites += synced.scalarWrites;
    result.persisted = toggled.legacyChanged || synced.legacyChanged;
    if (marker == EnvelopeMarkerEditing::Marker::Loop) {
        markerState.loopSelected = toggled.buttonSelected;
    } else {
        markerState.sustainSelected = toggled.buttonSelected;
    }
    if (result.persisted) {
        const auto accept = accepted;
        if (accept && !accept(target)) {
            return {};
        }
        if (!current(held, serial) || !admitted()) {
            return {};
        }
        result.globalRefresh = effects(PointListInteraction::Phase::Movement, true).globalRefresh;
        invalidate();
        const auto preparation = prepare(target, expected, result.globalRefresh);
        result.prepared = preparation.prepared;
        if (result.prepared) {
            ready = false;
        }
    }
    return result;
}

std::shared_ptr<const VertexScalarContext> EnvelopeEditSource::captureContext() {
    VertexScalarContext::Limits limits;
    limits.fill({ 0.f, 1.f });
    limits[Vertex::Phase] = { 0.f, juce::MathConstants<float>::sqrt2 };
    const auto target = selection.target();
    auto* expected = selection.mesh();
    const auto epoch = lifetime->epoch;
    const std::weak_ptr<Lifetime> weak = lifetime;
    const auto resolve = [weak, target, expected, epoch]() -> EnvelopeEditSource* {
        const auto held = weak.lock();
        return held && held->owner != nullptr && held->epoch == epoch && held->owner->checked(target, expected)
                ? held->owner : nullptr;
    };
    const auto prepare = [resolve, target, expected](bool global) {
        auto* owner = resolve();
        if (owner == nullptr) {
            return VertexScalarContext::Preparation {};
        }
        owner->invalidate();
        const auto result = owner->prepare(target, expected, global);
        if (result.prepared) {
            owner->ready = false;
        }
        return result;
    };
    const auto feedback = scalar.acceptedFeedback(target, [resolve] {
        if (auto* owner = resolve()) {
            if (owner->paintCoordinates) {
                owner->paintCoordinates();
            }
            owner->view.refreshBox();
        }
    });
    return VertexScalarContext::capture(target, expected, selection.selected(), selection.frames(),
            [this](Vertex* vertex) { return selection.indexOf(vertex); }, VertexPropertySpec::envelope(), limits,
            prepared.snapshot.wrapsVertices(), true,
            [resolve](bool reduced) {
                if (auto* owner = resolve()) {
                    owner->detail(reduced);
                }
            }, [prepare](bool) { return prepare(true); }, feedback,
            [this](VertCube* cube) { return selection.cubeIndexOf(cube); },
            [resolve, prepare] {
                auto* owner = resolve();
                return owner != nullptr ? prepare(owner->effects(PointListInteraction::Phase::Movement, true).globalRefresh)
                        : VertexScalarContext::Preparation {};
            }, [prepare] { return prepare(true); }, collision, [resolve, target, expected] {
                if (auto* owner = resolve()) {
                    owner->completeValue(target, expected);
                }
            });
}

void EnvelopeEditSource::observe(VertexScalarContext::Observer observer) {
    scalar.observe(std::move(observer));
}

void EnvelopeEditSource::setEraseCommand(EraseSelectedCommand command) {
    scalar.setEraseCommand(std::move(command));
}

void EnvelopeEditSource::prepareContext() {
    scalar.prepare(captureContext());
}

void EnvelopeEditSource::prepareContext(std::shared_ptr<const VertexScalarContext> context) {
    scalar.prepare(std::move(context));
}

void EnvelopeEditSource::notify(bool focused) const {
    scalar.notify(focused);
}

std::shared_ptr<const VertexScalarContext> EnvelopeEditSource::scalarContext() const {
    return scalar.context();
}

}
