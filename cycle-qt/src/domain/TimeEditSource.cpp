#include <algorithm>
#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MorphPositioner.h>
#include <Util/CycleEnums.h>

#include "TimeEditSource.h"
#include "SurfaceScalarSources.h"
#include "TimeAuthoredView.h"

namespace CycleQt {
namespace {

constexpr int group = LayerGroups::GroupTime;

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

}

TimeEditSource::TimeEditSource(SingletonRepo& repo, TimeAuthoredView& view, Callbacks callbacks) :
        library       (repo.get<MeshLibrary>("MeshLibrary"))
    ,   positioner    (repo.getMorphPosition())
    ,   settings      (repo.get<Settings>("Settings"))
    ,   view          (view)
    ,   graphics      (repo)
    ,   callbacks     (std::move(callbacks))
    ,   targetLookups (std::make_shared<std::size_t>(0)) {
}

TimeEditSource::~TimeEditSource() = default;

std::optional<TimeEditSource::Admission> TimeEditSource::inspect() const {
    const auto next = library.currentLayerTarget(group);
    auto* mesh = library.getCurrentMesh(group);
    if (mesh == nullptr || library.getEffectiveMesh(group) != mesh || !library.isCurrentLayerTarget(next)) {
        return std::nullopt;
    }
    return Admission { next, mesh, !sameTarget(target(), next) || this->mesh() != mesh };
}

void TimeEditSource::adopt(const TimeGraphicSource::Publication& prepared, bool bindingChanged,
                           std::optional<PreparedMeshSelection::PreparedGeometry> geometry) {
    const bool geometryChanged = view.geometryChanged(prepared.snapshot, bindingChanged);
    if (bindingChanged) {
        collision = std::make_shared<CollisionDetector>(nullptr, CollisionDetector::Time);
    }
    ready = true;
    view.setPrepared(true);
    if (geometryChanged) {
        const bool retain = view.cache().retainsCoordinatePreparation(view.ranges(), links());
        view.copyGeometry(prepared.snapshot, std::move(geometry));
        if (retain) {
            view.cache().retainFramesForCurrentSelection();
            view.cache().copySelectionCoordinates(false);
        }
        publishSelection(!retain);
        if (bindingChanged) {
            notify();
        }
    } else {
        refreshFacts();
    }
}

void TimeEditSource::refreshFacts() {
    if (!ready) {
        callbacks.presentation();
        return;
    }
    const bool rangeChanged = view.rangesChanged();
    const bool selectionChanged = view.cache().selectionChanged();
    const bool linksChanged = view.cache().linksChanged(links());
    if (rangeChanged) {
        view.copyGeometry(view.cache().snapshot());
    }
    if (selectionChanged || linksChanged || rangeChanged) {
        publishSelection(true);
        if (selectionChanged || linksChanged) {
            prepareContext();
        }
        if (selectionChanged) {
            notify();
        }
    } else {
        callbacks.presentation();
    }
}

void TimeEditSource::prepareSelectedFrames() {
    view.cache().prepareSelectedFrames(links(), positioner.getMorphPosition());
}

void TimeEditSource::publishSelection(bool copyCoordinates) {
    if (copyCoordinates) {
        prepareSelectedFrames();
        if (!scalar.context()) {
            prepareContext();
        } else {
            retainContext();
        }
        view.cache().copySelectionCoordinates(true);
    }
    view.publishSelection(admitted());
    callbacks.presentation();
}

void TimeEditSource::awaitPrepared() {
    ready = false;
    view.setPrepared(false);
}
void TimeEditSource::retireContext() { scalar.retire(); }
void TimeEditSource::retireQuiet() { scalar.retireQuiet(); }

void TimeEditSource::retire() {
    ready = false;
    collision.reset();
}

bool TimeEditSource::bound() const {
    return target().group == group && library.isCurrentEditableMesh(target(), mesh());
}

bool TimeEditSource::admitted() const { return ready && bound(); }
const MeshLibrary::LayerTarget& TimeEditSource::target() const { return view.cache().target(); }
Mesh* TimeEditSource::mesh() const { return view.cache().mesh(); }
TimeGraphicSource::Publication TimeEditSource::preparedCurrent() const { return graphics.preparedCurrent(); }
bool TimeEditSource::prepareBound() {
    if (!admitted()) {
        return false;
    }
    const auto prepared = graphics.prepareBoundEdit(mesh());
    const bool completed = prepared.status == TimeGraphicSource::Status::Ready
            || prepared.status == TimeGraphicSource::Status::Empty;
    if (completed) {
        callbacks.adoptLocal(prepared.status);
    }
    return completed;
}

PointListInteraction::Effects TimeEditSource::effects(PointListInteraction::Phase phase, bool prepare,
                                                     bool firstMove, bool loweredDetail) const {
    return PointListInteraction::effects(phase,
            { prepare, firstMove, loweredDetail,
              settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0,
              active(), true, false });
}

MeshPencil::Context TimeEditSource::pencilContext(const PointInteractionContext& context) const {
    return { view.cache().snapshot(), interactionMorph(),
             { context.bounds, context.zoom, context.bounds.width, context.bounds.height }, links(), active() };
}
bool TimeEditSource::active() const { return graphics.isCurrentActive(); }
void TimeEditSource::setParameterDetail(bool reduced) { graphics.setParameterDetail(reduced); }
std::size_t TimeEditSource::boundPreparations() const { return graphics.counts().crossSections; }

MeshSelectionGeometry::Links TimeEditSource::links() const {
    return { settings.getGlobalSettingValue(AppSettings::LinkYellow) == 1,
             settings.getGlobalSettingValue(AppSettings::LinkRed) == 1,
             settings.getGlobalSettingValue(AppSettings::LinkBlue) == 1 };
}

MorphPosition TimeEditSource::interactionMorph() const {
    const auto* props = library.getCurrentProps(group);
    const auto channel = props != nullptr ? std::optional<int>(props->scratchChan) : std::nullopt;
    return Mesh2DSelection::interactionMorph(positioner, false, true, channel);
}

VertexCoordinateEdits::Target TimeEditSource::coordinateTarget(
        const MeshLibrary::LayerTarget& captured, Vertex* vertex) const {
    const int index = view.cache().indexOf(vertex);
    if (index < 0) {
        return {};
    }
    // Replay remains a durable library target after this source/view is retired.
    return { [storage = &library, work = targetLookups, captured, index, vertex] {
        ++*work;
        return storage->resolveVertexTarget(captured, index, vertex);
    }, captured.layer, index, true, captured };
}

VertexCoordinateEdits::Target TimeEditSource::captureCoordinateTarget(Vertex* vertex) const {
    return view.cache().captureCoordinateTarget(vertex);
}

MeshPointStorageView TimeEditSource::storageView() const {
    const auto& cache = view.cache();
    if (!cache.storageCurrent()) {
        return {};
    }
    return { target(), mesh(), [this](Vertex* vertex) { return view.cache().indexOf(vertex); },
             [this](VertCube* cube) { return view.cache().cubeIndexOf(cube); } };
}

MeshPointDrag::Binding TimeEditSource::dragBinding() {
    return { target(), mesh(), [this, captured = target()](Vertex* vertex) {
        return coordinateTarget(captured, vertex);
    }, collision };
}

MeshPencil::Binding TimeEditSource::pencilBinding() {
    return { target(), mesh(), [this, captured = target()](Vertex* vertex) {
        return coordinateTarget(captured, vertex);
    } };
}

std::optional<CurveReshapeGesture::MovingTargets> TimeEditSource::reshapeTargets(
        const CurveReshapeGesture::Target& captured, const PointInteractionContext& context) {
    auto* vertex = captured.resolve();
    auto* cube = view.cache().current().cube;
    if (vertex == nullptr || (cube != nullptr
            && std::find(vertex->owners.begin(), vertex->owners.end(), cube) == vertex->owners.end())) {
        return std::nullopt;
    }
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    const auto targets = MeshSelectionGeometry::linkedTargets(cube, vertex, dimensions, links());
    const float scale = CurveReshapeStrategy::movementScale(cube,
            { dimensions, view.worldPointer(context), interactionMorph(),
              { context.bounds, context.zoom, context.bounds.width, context.bounds.height },
              [this](int dimension) { return positioner.getValue(dimension); },
              [this](int dimension) {
        const auto linking = links();
        return dimension == Vertex::Time ? linking.time : dimension == Vertex::Red ? linking.red : linking.blue;
    } });
    return CurveReshapeGesture::MovingTargets { targets, scale, [this, binding = captured.binding](Vertex* point) {
        const auto checked = coordinateTarget(binding, point);
        return checked.resolve ? checked.resolve() : nullptr;
    } };
}

MeshPointDrag::Context TimeEditSource::dragContext(const PointInteractionContext& context, const Vertex2& world) {
    const auto& pointer = context.pointer;
    auto& selected = library.getSelectedByType(group);
    const PointListInteraction::Modifiers keys {
        pointer.modifiers.isCommandDown(), pointer.modifiers.isShiftDown(), pointer.modifiers.isAltDown()
    };
    return { world, { context.minorX, context.minorY }, keys,
             pointer.leftButtonDown, pointer.rightButtonDown, selected, interactionMorph(),
             positioner.getMorphPosition(), links(), [this, &context, &selected](Vertex* vertex) {
        const juce::Range<float> fallback(0.f, TimeGraphicSource::authoringPhaseMaximum);
        return context.pointer.modifiers.isAltDown() && selected.size() == 1
                ? MeshSelectionGeometry::adjacentPhaseLimits(vertex, view.cache().snapshot().intercepts(), Vertex::Phase,
                        context.zoom.xMaximum, fallback) : fallback;
    }, view.cache().snapshot().wrapsVertices() };
}

std::optional<SelectionGesture::HandleCapture> TimeEditSource::captureSelection(
        const MeshLibrary::LayerTarget& captured, std::shared_ptr<CollisionDetector> collider) {
    auto& cache = view.cache();
    PreparedMeshSelection::GroupHandleFacts facts;
    facts.pivots = cache.selectionPivots(positioner.getMorphPosition());
    facts.collision = std::move(collider);
    facts.xLimits = { 0.f, TimeGraphicSource::authoringPhaseMaximum };
    facts.yLimits = { 0.f, 1.f };
    facts.captureTarget = [this, captured](Vertex* vertex) { return coordinateTarget(captured, vertex); };
    facts.phaseLimits = [this, limits = facts.xLimits](Vertex* vertex, const Vertex2& proposed,
                                                    const SelectionGesture::Context& context) {
        return context.alt && library.getSelectedByType(group).size() == 1
                ? MeshSelectionGeometry::adjacentPhaseLimitsAt(vertex, view.cache().snapshot().intercepts(),
                        proposed.x, context.viewport.zoom.xMaximum, limits) : limits;
    };
    facts.collisionEnabled = [this] { return settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1; };
    return cache.captureHandle(std::move(facts));
}

SelectionGesture::Binding TimeEditSource::selectionBinding() {
    return view.cache().selectionBinding(target(), [this] { return interactionMorph(); },
            [this, captured = target(), collider = collision] { return captureSelection(captured, collider); });
}

VertexScalarContext::Context TimeEditSource::captureContext() {
    auto& cache = view.cache();
    auto policy = SurfaceScalarSources::time(graphics, target(), mesh(), settings,
            SurfaceScalarSources::TimeAccess::RenderRole);
    const auto feedback = scalar.acceptedFeedback(target(), [this] {
        if (admitted()) {
            if (view.context()) {
                view.refreshBox(*view.context());
            }
            view.cache().copySelectionCoordinates(true);
            publishSelection(false);
        }
    });
    return VertexScalarContext::capture(target(), mesh(), cache.selected(), cache.frames(),
            [this](Vertex* vertex) { return view.cache().indexOf(vertex); }, std::move(policy.spec), policy.limits,
            cache.snapshot().wrapsVertices(), true, std::move(policy.detail), std::move(policy.prepare),
            feedback, [this](VertCube* cube) { return view.cache().cubeIndexOf(cube); },
            std::move(policy.gainValue), std::move(policy.gainEnd), collision, {}, policy.guideGraphics);
}

void TimeEditSource::observe(VertexScalarContext::Observer observer) { scalar.observe(std::move(observer)); }
void TimeEditSource::setEraseCommand(EraseSelectedCommand command) { scalar.setEraseCommand(std::move(command)); }
void TimeEditSource::prepareContext() { scalar.prepare(captureContext()); }
void TimeEditSource::retainContext() { scalar.prepare(scalar.context()); }
void TimeEditSource::notify(bool focused) { scalar.notify(focused); }
VertexScalarContext::Context TimeEditSource::context() const { return scalar.context(); }

}
