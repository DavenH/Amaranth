#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Inter/MorphPositioner.h>
#include <UI/Presentation/CurvePresentation.h>
#include <UI/Presentation/SpectrumAuthoringPresentation.h>
#include <Util/CycleEnums.h>

#include "SpectrumAuthoredView.h"

namespace CycleQt {

SpectrumAuthoredView::PreparedStage::PreparedStage(const MeshLibrary::LayerTarget& target, Mesh* expectedMesh,
        Rasterization::SnapshotView snapshot, Product product) :
        target       (target)
    ,   expectedMesh (expectedMesh)
    ,   snapshot     (std::move(snapshot))
    ,   product      (std::move(product)) {
}

SpectrumAuthoredView::SpectrumAuthoredView(
        SingletonRepo& repo, PreparedMeshSelection& cache, SelectionGesture& selection) :
        library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   settings   (repo.get<Settings>("Settings"))
    ,   positioner (repo.getMorphPosition())
    ,   cache      (cache)
    ,   selection  (selection)
    ,   depth      (repo)
    ,   pointer    (cache, selection,
                    Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue), { 0.f, 1.f }) {
}

SpectrumAuthoredView::GeometryUpdate SpectrumAuthoredView::adoptGeometry(
        const MeshLibrary::LayerTarget& target, Mesh* mesh, const Rasterization::SnapshotView& snapshot,
        std::vector<Mesh2DSelection::DepthRange> ranges, MeshSelectionGeometry::Links links, bool bindingChanged,
        PreparedStage* staged) {
    const bool changed = bindingChanged || cache.rangesChanged(ranges)
            || &cache.snapshot().intercepts() != &snapshot.intercepts();
    const bool retained = !bindingChanged && cache.retainsCoordinatePreparation(ranges, links);
    if (changed) {
        if (bindingChanged) {
            cache.bind(target, mesh);
        }
        const bool installed = staged && staged->geometry && staged->geometry->matches(target, mesh, snapshot, ranges)
                && cache.installGeometry(std::move(*staged->geometry));
        if (!installed) {
            cache.copyGeometry(snapshot, std::move(ranges));
        }
        current.geometryRevision = installed ? staged->product.geometryRevision : ++geometryRevisions;
    }
    return { changed, cache.selectionChanged(), retained, cache.linksChanged(links) };
}

bool SpectrumAuthoredView::matchesPrepared(const MeshLibrary::LayerTarget& target, Mesh* mesh,
        const Rasterization::SnapshotView& snapshot, const std::vector<Mesh2DSelection::DepthRange>& ranges) const {
    if (!preparedStage || preparedStage->expectedMesh != mesh
            || preparedStage->target.generation != target.generation || preparedStage->target.slot != target.slot
            || preparedStage->target.group != target.group || preparedStage->target.layer != target.layer
            || &preparedStage->snapshot.intercepts() != &snapshot.intercepts()) {
        return false;
    }
    return preparedStage->geometry ? preparedStage->geometry->matches(target, mesh, snapshot, ranges)
            : !cache.rangesChanged(ranges);
}

SpectrumAuthoredView::Product SpectrumAuthoredView::preparePresentation(
        const MeshLibrary::LayerTarget& target, Mesh* mesh, const Rasterization::SnapshotView& snapshot,
        std::vector<Mesh2DSelection::DepthRange> ranges, bool bindingChanged, std::uint64_t nextScratchRevision) {
    const int nextStage = settings.getGlobalSettingValue(AppSettings::ViewStage);
    bool changed {};
    if (!matchesPrepared(target, mesh, snapshot, ranges)) {
        PreparedStage staged(target, mesh, snapshot, current);
        staged.product.target = target;
        const bool geometryChanged = bindingChanged || cache.rangesChanged(ranges)
                || &cache.snapshot().intercepts() != &snapshot.intercepts();
        if (geometryChanged) {
            staged.geometry = cache.prepareGeometry(target, mesh, snapshot, std::move(ranges));
            staged.product.geometry = staged.geometry->geometry;
            staged.product.selection = cache.displaySelection(*staged.geometry);
            staged.product.geometryRevision = ++geometryRevisions;
            staged.product.selectionRevision = ++selectionRevisions;
            changed = true;
        }
        preparedStage = std::move(staged);
    }
    auto& staged = *preparedStage;
    const bool depthChanged = staged.stage != nextStage
            || (depth.hasScratchDependency() && staged.scratchRevision != nextScratchRevision);
    if ((staged.geometry || depthInvalidated || stage != nextStage
            || (depth.hasScratchDependency() && scratchRevision != nextScratchRevision))
            && (!staged.depthPrepared || depthChanged)) {
        staged.product.depthLines = prepareDepth(snapshot, target.group, nextStage, bindingChanged);
        staged.product.depthRevision = ++depthRevisions;
        staged.depthPrepared = true;
        changed = true;
    }
    staged.stage = nextStage;
    staged.scratchRevision = nextScratchRevision;
    const bool visible = staged.product.geometry && presentationVisible();
    const int pointSize = settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    changed |= staged.product.visible != visible || staged.product.pointSizeScale != pointSize;
    staged.product.visible = visible;
    staged.product.pointSizeScale = pointSize;
    if (changed) {
        staged.product.publicationRevision = ++publications;
    }
    return staged.product;
}

std::optional<SpectrumAuthoredView::PreparedStage> SpectrumAuthoredView::takePrepared(
        const MeshLibrary::LayerTarget& target, Mesh* mesh, const Rasterization::SnapshotView& snapshot,
        const std::vector<Mesh2DSelection::DepthRange>& ranges) {
    if (!matchesPrepared(target, mesh, snapshot, ranges)) {
        preparedStage.reset();
        return std::nullopt;
    }
    return std::exchange(preparedStage, std::nullopt);
}

void SpectrumAuthoredView::discardPrepared() { preparedStage.reset(); }

void SpectrumAuthoredView::copySelectionCoordinates(bool includeLogical) {
    cache.copySelectionCoordinates(includeLogical);
    current.selectionRevision = ++selectionRevisions;
}

std::shared_ptr<const DepthLinePresentation::Prepared> SpectrumAuthoredView::prepareDepth(
        const Rasterization::SnapshotView& snapshot, int group, int nextStage, bool bindingChanged) {
    const auto* props = library.getCurrentProps(group);
    const auto channel = props != nullptr ? std::optional<int>(props->scratchChan) : std::nullopt;
    const SpectrumAuthoringPresentation::Style style;
    const LinePathPreparation::Context context { Vertex::Phase, Vertex::Amp,
            style.guidePathsApplicable, style.speedPathsApplicable, positioner.getMorphPosition() };
    const auto admitted = bindingChanged ? std::function<bool(VertCube*)> {}
            : std::function<bool(VertCube*)>([this](VertCube* cube) { return cache.cubeIndexOf(cube) >= 0; });
    return depth.prepare(snapshot, context,
            { channel, SpectrumAuthoringPresentation::scratchApplicable(nextStage) }, {}, admitted);
}

void SpectrumAuthoredView::refreshDepth(bool geometryChanged, std::uint64_t nextScratchRevision, PreparedStage* staged) {
    const int nextStage = settings.getGlobalSettingValue(AppSettings::ViewStage);
    if (staged && staged->depthPrepared && staged->stage == nextStage
            && staged->scratchRevision == nextScratchRevision) {
        lines = std::move(staged->product.depthLines);
        stage = nextStage;
        scratchRevision = nextScratchRevision;
        depthInvalidated = false;
        current.depthRevision = staged->product.depthRevision;
        return;
    }
    if (!geometryChanged && !depthInvalidated && stage == nextStage
            && (!depth.hasScratchDependency() || scratchRevision == nextScratchRevision)) {
        return;
    }
    lines = prepareDepth(cache.snapshot(), cache.target().group, nextStage, false);
    stage = nextStage;
    scratchRevision = nextScratchRevision;
    depthInvalidated = false;
    current.depthRevision = ++depthRevisions;
}

void SpectrumAuthoredView::clearInteraction() {
    discardPrepared();
    cache.clearInteraction();
    pointer.clearBinding(MeshSelectionView::Interior::Keep);
}

void SpectrumAuthoredView::retire() {
    discardPrepared();
    cache.clear();
    depth.retire();
    lines.reset();
    pointer.clearBinding(MeshSelectionView::Interior::Keep);
    depthInvalidated = true;
    current.geometryRevision = ++geometryRevisions;
    current.selectionRevision = ++selectionRevisions;
}

void SpectrumAuthoredView::guidePublished(const MeshLibrary::LayerTarget& target, bool published, bool global) {
    if (published && target.generation == library.getLoadGeneration() && (global || library.isLayerTarget(target))) {
        const bool affected = global ? depth.guideAffectsDepth(-1) || depth.hasScratchDependency()
                : depth.guideAffectsDepth(target.layer);
        depthInvalidated |= affected;
        if (affected && preparedStage) {
            preparedStage->depthPrepared = false;
        }
    }
}

void SpectrumAuthoredView::envelopePublished(int group, bool global) {
    const bool affected = global ? depth.hasScratchDependency() : depth.envelopeAffectsDepth(group);
    depthInvalidated |= affected;
    if (affected && preparedStage) {
        preparedStage->depthPrepared = false;
    }
}

void SpectrumAuthoredView::beginPointer() { pointer.beginPointer(); }

void SpectrumAuthoredView::position(const Context& context) {
    pointer.position(context);
    locatedWorld = pointer.pointer().world;
}

bool SpectrumAuthoredView::hover(const Context& context, const MorphPosition& interactionMorph) {
    const bool changed = pointer.hover(context, interactionMorph, context.snapModifiers.isAltDown());
    locatedWorld = pointer.pointer().world;
    return changed;
}

bool SpectrumAuthoredView::locateLinked(const Vertex2& world, const MeshSelectionGeometry::Viewport& viewport,
                                      const MorphPosition& interactionMorph) {
    locatedWorld = world;
    return cache.locate(world, viewport, interactionMorph);
}

void SpectrumAuthoredView::relocate(const MorphPosition& interactionMorph) {
    if (pointer.context()) {
        const auto& context = *pointer.context();
        cache.locate(locatedWorld, { context.bounds, context.zoom, context.bounds.width, context.bounds.height },
                interactionMorph);
    }
}

void SpectrumAuthoredView::leave() { pointer.leave(); }

void SpectrumAuthoredView::retainView(const Context& context) {
    auto retained = pointer.context().value_or(context);
    retained.bounds = context.bounds;
    retained.zoom = context.zoom;
    pointer.retainInput(retained);
}

void SpectrumAuthoredView::reprojectView(bool notifying) {
    if (!pointer.context()) {
        return;
    }
    if (notifying) {
        refreshBounds();
    } else {
        pointer.directViewChanged(*pointer.context());
    }
}

void SpectrumAuthoredView::refreshBounds() {
    if (pointer.context()) {
        selection.refreshBox(groupContext(*pointer.context()));
    } else {
        selection.resetBox();
    }
}

void SpectrumAuthoredView::resetBox() { pointer.resetBox(MeshSelectionView::Interior::Keep); }

SelectionGesture::Context SpectrumAuthoredView::groupContext(const Context& context) const {
    return MeshSelectionView::selectionContext(context, locatedWorld, context.snapModifiers.isAltDown());
}

PointListInteraction::SelectorAction SpectrumAuthoredView::action(const Context& context, bool selectWithRight) const {
    return pointer.action(context, selectWithRight, groupContext(context));
}

bool SpectrumAuthoredView::publish(const Publication& facts, bool selectionChanged) {
    auto next = current;
    next.target = cache.target();
    next.geometry = cache.geometry();
    next.depthLines = lines;
    next.pencilPath = facts.pencilPath;
    next.valid = facts.admitted;
    next.pressed = facts.pressedToken != 0;
    next.pressedToken = facts.pressedToken;
    next.visible = next.geometry && presentationVisible();
    next.pointSizeScale = settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    next.outlineWidth = CurvePresentation::outlineWidth(facts.displayBound && pointer.isNearCurve());
    next.leftSelectionAvailable = facts.leftAvailable;
    next.rightSelectionAvailable = facts.rightAvailable;
    // Preserve Spectrum's existing literal boxing fact, distinct from Envelope.
    next.cursor = pointer.cursor(facts.admitted, facts.displayBound, false, facts.tool);
    if (selectionChanged || !next.selection) {
        next.selection = cache.publication(facts.displayBound);
    }
    auto overlay = selection.overlay(cache.logicalWorld(), pointer.highlightedEdge(), pointer.isMouseOver());
    if (!next.selectionOverlay || !(*next.selectionOverlay == overlay)) {
        next.selectionOverlay = std::make_shared<const SelectionOverlayPresentation::State>(std::move(overlay));
    }
    if (next.geometry == current.geometry && next.selection == current.selection && next.depthLines == current.depthLines
            && next.selectionOverlay == current.selectionOverlay && next.pencilPath == current.pencilPath
            && next.valid == current.valid && next.pressedToken == current.pressedToken && next.visible == current.visible
            && next.pointSizeScale == current.pointSizeScale && next.outlineWidth == current.outlineWidth
            && next.leftSelectionAvailable == current.leftSelectionAvailable
            && next.rightSelectionAvailable == current.rightSelectionAvailable && next.cursor == current.cursor) {
        return false;
    }
    next.publicationRevision = ++publications;
    current = std::move(next);
    return true;
}

bool SpectrumAuthoredView::presentationVisible() const {
    return PointOverlayPresentation::visible(
            settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0, pointer.isMouseOver());
}

}
