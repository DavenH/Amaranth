#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MeshClickSelection.h>
#include <Inter/MorphPositioner.h>
#include <Util/CycleEnums.h>

#include "FlatPointState.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& first, const MeshLibrary::LayerTarget& second) {
    return first.generation == second.generation && first.slot == second.slot
            && first.group == second.group && first.layer == second.layer;
}

}

struct FlatPointState::Lifetime {
    FlatPointState* owner {};
    std::uint64_t epoch {};
};

FlatPointState::FlatPointState(SingletonRepo& repo, SessionHistory& history, VertexCoordinateEdits& edits,
                             Spec spec, FlatPointSource source) :
        library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   settings   (repo.get<Settings>("Settings"))
    ,   positioner (repo.getMorphPosition())
    ,   spec       (spec)
    ,   source     (std::move(source))
    ,   points     (library, dimensions, false, false)
    ,   selection  (library, history, edits, { this->spec.group, dimensions, false })
    ,   view       (settings, points, selection, dimensions, this->spec.phaseLimits)
    ,   collision  (std::make_shared<CollisionDetector>(nullptr, CollisionDetector::Time))
    ,   lifetime   (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

FlatPointState::~FlatPointState() {
    lifetime->owner = nullptr;
    scalar.retireQuiet();
}

bool FlatPointState::bound() const {
    return source.currentBinding && source.currentBinding(points.target(), points.mesh());
}

FlatPointState::BindingUpdate FlatPointState::bindingUpdate() const {
    const auto target = library.currentLayerTarget(spec.group);
    auto* mesh = library.isCurrentLayerTarget(target) ? library.getCurrentMesh(spec.group) : nullptr;
    const bool changed = !sameTarget(target, points.target()) || mesh != points.mesh();
    const bool preview = !changed && mesh != nullptr && library.getEffectiveMesh(spec.group) != mesh;
    const bool bindingChanged = !preview && (changed || (view.product().valid && !source.currentBinding(target, mesh)));
    return { target, mesh, preview, bindingChanged };
}

void FlatPointState::clearMovingFrames() {
    xy.clear();
    horizontal.clear();
    all.clear();
}

void FlatPointState::bind(const BindingUpdate& update) {
    clearMovingFrames();
    points.clear();
    points.bind(update.target, update.mesh);
    view.clearBinding();
}

void FlatPointState::clearBinding() {
    points.clear();
    clearMovingFrames();
    view.clearBinding();
}

void FlatPointState::clearInteraction() {
    points.clearInteraction();
    clearMovingFrames();
    selection.retire(points.target());
    view.resetBox();
}

void FlatPointState::preparePreview(const BindingUpdate& update, const Publication& facts) {
    auto* effective = library.getEffectiveMesh(spec.group);
    if (source.currentDisplayBinding(update.target, effective)) {
        view.preparePreviewGeometry(update.target, effective, source.availableRaw(), facts);
    } else {
        view.metadata(facts);
    }
}

bool FlatPointState::adoptGeometry(const Publication& facts, bool bindingChanged) {
    if (!view.adoptGeometry(source.availableRaw(), bindingChanged)) {
        view.metadata(facts);
        return false;
    }
    view.publishSelection(facts, true);
    return true;
}

bool FlatPointState::installPrepared(const Target& target, const Rasterization::SnapshotView& raw,
                                     const Publication& facts) {
    if (!sameTarget(target, points.target())) {
        return false;
    }
    auto* effective = library.getEffectiveMesh(spec.group);
    if (effective != points.mesh()) {
        return view.preparePreviewGeometry(target, effective, raw, facts);
    }
    if (!library.isCurrentLayerTarget(target) || library.getCurrentMesh(spec.group) != points.mesh()) {
        return false;
    }
    if (view.adoptGeometry(raw, false)) {
        view.publishSelection(facts, true);
    } else {
        view.metadata(facts);
    }
    return true;
}

std::optional<FlatPointInstallation> FlatPointState::prepareInstallation(const Target& target,
        const Rasterization::SnapshotView& raw, const Publication& facts,
        const SurfaceEditEffects::Source& captured) {
    const auto previousGeometry = view.product().geometryRevision;
    if (!installPrepared(target, raw, facts)) {
        return std::nullopt;
    }
    FlatPointInstallation result { view.product(), std::nullopt,
        [held = lifetime, epoch = lifetime->epoch] {
            return held->owner != nullptr && held->epoch == epoch;
        } };
    if (bound() && (!scalar.context() || view.product().geometryRevision != previousGeometry)) {
        result.scalar = scalar.install(captureScalar(captured));
    }
    return result;
}

void FlatPointState::prepareSelectedFrames(const Publication& facts) {
    points.prepareSelectedFrames({}, positioner.getMorphPosition());
    view.publishSelection(facts, true);
}

void FlatPointState::prepareFrames(const Publication& facts) {
    const auto& hit = points.current();
    Mesh2DSelection::prepareMovingFrames({ xy, horizontal, all }, hit.cube, hit.vertex, {}, dimensions,
            positioner.getMorphPosition(), [this](VertCube* cube, Vertex* vertex) {
        return MeshSelectionGeometry::linkedTargets(cube, vertex, dimensions, {});
    });
    ++counts.framePreparations;
    points.prepareSelectedFrames({}, positioner.getMorphPosition());
    pivots = points.selectionPivots(positioner.getMorphPosition());
    const auto overlay = selection.overlay({}, -1, false);
    cornersStart = overlay.transformedCorners
            ? std::optional<std::array<Vertex2, 4>>(overlay.transformedCorners->points) : std::nullopt;
    view.publishSelection(facts, true);
}

void FlatPointState::clearClickSelection(const Publication& facts) {
    selection.clearSelection();
    points.clearSelectedFrames();
    view.resetBox();
    view.publishSelection(facts, true);
}

bool FlatPointState::select(const Context& context, const std::function<bool()>& prepared) {
    MeshClickSelection::Hooks hooks;
    hooks.fallback = [this] { return points.fallback(view.pointer().world, positioner.getMorphPosition()); };
    hooks.refreshBounds = [this] { view.refreshBox(); };
    hooks.prepareSelectedFrames = [this] { points.prepareSelectedFrames({}, positioner.getMorphPosition()); };
    hooks.prepareFramesAndNotify = prepared;
    return MeshClickSelection::apply({ library.getSelectedByType(spec.group), points.current().vertex, false },
            context.pointer.modifiers.isShiftDown(), hooks).has_value();
}

MeshPointDrag::Context FlatPointState::dragContext(const Context& context, const Vertex2& world) {
    auto& selected = library.getSelectedByType(points.target().group);
    const auto keys = context.pointer.modifiers;
    const auto snapping = context.snapModifiers;
    const auto morph = positioner.getMorphPosition();
    return { world, { context.minorX, context.minorY },
             { keys.isCommandDown(), keys.isShiftDown(), keys.isAltDown() },
             context.pointer.leftButtonDown, context.pointer.rightButtonDown, selected, morph, morph, {},
             [snapshot = points.snapshot(), selection = &selected, alt = snapping.isAltDown(),
              maximum = context.zoom.xMaximum, limits = spec.phaseLimits](Vertex* vertex) {
                 return alt && selection->size() == 1 ? MeshSelectionGeometry::adjacentPhaseLimits(
                         vertex, snapshot.intercepts(), Vertex::Phase, maximum, limits) : limits;
             }, false, {}, spec.amplitudeLimits, false, false,
             PointListInteraction::Modifiers {
                 snapping.isCommandDown(), snapping.isShiftDown(), snapping.isAltDown()
             } };
}

SelectionGesture::Binding FlatPointState::selectionBinding() {
    return points.selectionBinding(points.target(), [this] { return positioner.getMorphPosition(); },
            [this, pivots = pivots, cornersStart = cornersStart] {
        PreparedMeshSelection::GroupHandleFacts facts;
        facts.pivots = pivots;
        facts.cornersStart = cornersStart;
        facts.collision = collision;
        facts.xLimits = spec.phaseLimits;
        facts.yLimits = spec.amplitudeLimits;
        facts.retention = PreparedMeshSelection::FrameRetention::Borrow;
        facts.captureTarget = [this](Vertex* vertex) { return points.captureCoordinateTarget(vertex); };
        facts.collisionEnabled = [this] {
            return settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1;
        };
        facts.phaseLimits = [snapshot = points.snapshot(), selected = &library.getSelectedByType(points.target().group),
                             limits = spec.phaseLimits](Vertex* vertex, const Vertex2& proposed,
                                                       const SelectionGesture::Context& context) {
            return context.alt && selected->size() == 1 ? MeshSelectionGeometry::adjacentPhaseLimitsAt(
                    vertex, snapshot.intercepts(), proposed.x, context.viewport.zoom.xMaximum, limits) : limits;
        };
        return points.captureHandle(std::move(facts));
    });
}

Mesh2DSelection::MovingFrames FlatPointState::movingPacks() { return { xy, horizontal, all }; }
FlatPointState::Frames FlatPointState::movingFrames() const { return { xy, horizontal, all, points.frames() }; }

FlatPointState* FlatPointState::resolve(const std::shared_ptr<Lifetime>& held, std::uint64_t epoch) {
    auto* owner = held->owner;
    return owner != nullptr && held->epoch == epoch && owner->bound() ? owner : nullptr;
}

SurfaceEditEffects::Source FlatPointState::captureEffects(FlatPointSource::PreparationPurpose purpose) const {
    const auto held = lifetime;
    const auto epoch = held->epoch;
    auto captured = source.captureEffects(points.target(), points.mesh(), purpose);
    SurfaceEditEffects::Source result;
    result.target = points.target();
    result.current = [held, epoch, current = captured.current] {
        return resolve(held, epoch) != nullptr && (!current || current());
    };
    result.active = [held, epoch, active = captured.active] {
        return resolve(held, epoch) != nullptr && active && active();
    };
    result.raw = [held, epoch, raw = captured.raw] {
        if (resolve(held, epoch) == nullptr || !raw || !raw()) {
            return false;
        }
        if (auto* owner = resolve(held, epoch)) {
            ++owner->counts.rawPreparations;
            return true;
        }
        return false;
    };
    if (captured.opposite) {
        result.opposite = [held, epoch, opposite = captured.opposite] {
            return resolve(held, epoch) != nullptr && opposite();
        };
    }
    result.detail = [held, epoch, detail = captured.detail](bool reduced) {
        if (auto* owner = resolve(held, epoch); owner != nullptr && detail) {
            ++owner->counts.detailDispatches;
            detail(reduced);
        }
    };
    result.publish = [held, epoch, publish = captured.publish](bool prepared, bool global) {
        if (auto* owner = resolve(held, epoch)) {
            owner->counts.globalRefreshes += global;
            if (publish) {
                publish(prepared, global);
            }
        }
    };
    return result;
}

void FlatPointState::invalidateBinding() { ++lifetime->epoch; }

VertexScalarContext::Context FlatPointState::captureScalar(const SurfaceEditEffects::Source& captured) {
    VertexScalarContext::Limits limits;
    limits.fill({ 0.f, 1.f });
    limits[Vertex::Phase] = spec.phaseLimits;
    limits[Vertex::Amp] = spec.amplitudeLimits;
    return VertexScalarContext::capture(points.target(), points.mesh(),
            library.getSelectedByType(points.target().group), points.frames(),
            [this](Vertex* vertex) { return points.indexOf(vertex); },
            VertexPropertySpec::pointList(), limits, false, false, captured.detail,
            source.captureScalarPreparation(captured), {}, {}, {}, {}, collision);
}

void FlatPointState::prepareScalar(const SurfaceEditEffects::Source& captured) {
    scalar.prepare(captureScalar(captured));
}

void FlatPointState::retireContextQuiet() { scalar.retireQuiet(); }
void FlatPointState::retireContext() { scalar.retire(); }
void FlatPointState::observe(VertexScalarContext::Observer observer) { scalar.observe(std::move(observer)); }
void FlatPointState::notify(bool focused) const { scalar.notify(focused); }
void FlatPointState::setEraseCommand(EraseSelectedCommand command) { scalar.setEraseCommand(std::move(command)); }
VertexScalarContext::Context FlatPointState::context() const { return scalar.context(); }

void FlatPointState::publishUnprepared(const Target& target) {
    ++counts.globalRefreshes;
    const auto publish = source.publishUnprepared;
    if (publish) {
        publish(target);
    }
}

}
