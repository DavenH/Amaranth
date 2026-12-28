#include <algorithm>
#include <utility>

#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>

#include "PreparedMeshSelection.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& first, const MeshLibrary::LayerTarget& second) {
    return first.generation == second.generation && first.slot == second.slot
            && first.group == second.group && first.layer == second.layer;
}

bool sameRanges(const std::vector<Mesh2DSelection::DepthRange>& first,
                const std::vector<Mesh2DSelection::DepthRange>& second) {
    return first.size() == second.size() && std::equal(first.begin(), first.end(), second.begin(),
            [](const auto& left, const auto& right) {
        return left.dimension == right.dimension && left.base == right.base && left.depth == right.depth;
    });
}

}

PreparedMeshSelection::PreparedGeometry::PreparedGeometry(
        MeshLibrary* library, const MeshLibrary::LayerTarget& target, Mesh* expectedMesh,
        Rasterization::SnapshotView snapshot, std::vector<Mesh2DSelection::DepthRange> ranges) :
        target       (target)
    ,   expectedMesh (expectedMesh)
    ,   snapshot     (std::move(snapshot))
    ,   ranges       (std::move(ranges))
    ,   library      (library) {
}

bool PreparedMeshSelection::PreparedGeometry::matches(
        const MeshLibrary::LayerTarget& target, const Mesh* expectedMesh, const Rasterization::SnapshotView& snapshot,
        const std::vector<Mesh2DSelection::DepthRange>& ranges) const {
    return geometry && library.get() != nullptr && sameTarget(this->target, target)
            && this->expectedMesh == expectedMesh && &this->snapshot.intercepts() == &snapshot.intercepts()
            && sameRanges(this->ranges, ranges);
}

PreparedMeshSelection::PreparedMeshSelection(MeshLibrary& library, const Dimensions& dimensions,
                                           bool envelope, bool cyclicLine) :
        library         (library)
    ,   libraryLifetime (&library)
    ,   dimensions      (dimensions)
    ,   envelope        (envelope)
    ,   cyclicLine      (cyclicLine)
    ,   storage         (library, cubeIndices) {
}

void PreparedMeshSelection::bind(const MeshLibrary::LayerTarget& target, Mesh* mesh) {
    retainCoordinates = false;
    binding = target;
    owner = mesh;
    indexStorage();
}

void PreparedMeshSelection::indexStorage() {
    counts.indexVisits += storage.rebuildVertices(owner);
    cubeIndices.clear();
    if (owner != nullptr) {
        counts.cubeIndexVisits += cubeIndices.rebuild(owner->getCubes());
    }
}

void PreparedMeshSelection::clearInteraction() {
    retainCoordinates = false;
    hit.vertex = nullptr;
    hit.cube = nullptr;
    logical.clear();
    moving.clear();
    selectedPoints.reset();
    logicalPoints.reset();
}

void PreparedMeshSelection::clear() {
    clearInteraction();
    owner = nullptr;
    binding = {};
    freePoints.clear();
    depthRanges.clear();
    storage.clear();
    cubeIndices.clear();
    geometryPoints.reset();
}

PreparedMeshSelection::PreparedGeometry PreparedMeshSelection::prepareGeometry(
        const MeshLibrary::LayerTarget& target, Mesh* expectedMesh, const Rasterization::SnapshotView& snapshot,
        std::vector<Mesh2DSelection::DepthRange> ranges) {
    auto* liveLibrary = libraryLifetime.get();
    PreparedGeometry result(liveLibrary, target, expectedMesh, snapshot, std::move(ranges));
    if (liveLibrary == nullptr || expectedMesh == nullptr || !liveLibrary->isCurrentLayerTarget(target)
            || liveLibrary->getEffectiveMesh(target.group) != expectedMesh) {
        return result;
    }
    counts.viewableVisits += expectedMesh->getVerts().size();
    Mesh2DSelection::prepareViewable(result.viewable, expectedMesh->getVerts(), dimensions, result.ranges);
    auto geometry = std::make_shared<PointOverlayPresentation::Geometry>();
    PointOverlayPresentation::copyIntercepts(geometry->intercepts, snapshot.intercepts(), dimensions.numHidden() > 0);
    PointOverlayPresentation::copyViewable(geometry->viewable, result.viewable);
    PointOverlayPresentation::interceptLine(geometry->line, snapshot.intercepts(), cyclicLine);
    counts.copiedPoints += geometry->intercepts.size() + geometry->viewable.size() + geometry->line.size();
    ++counts.geometryCopies;
    result.geometry = std::move(geometry);
    return result;
}

bool PreparedMeshSelection::installGeometry(PreparedGeometry geometry) {
    auto* liveLibrary = libraryLifetime.get();
    if (liveLibrary == nullptr || geometry.library.get() != liveLibrary || !geometry.geometry
            || geometry.expectedMesh == nullptr || owner != geometry.expectedMesh
            || !sameTarget(binding, geometry.target) || !liveLibrary->isCurrentLayerTarget(geometry.target)
            || liveLibrary->getEffectiveMesh(geometry.target.group) != geometry.expectedMesh) {
        return false;
    }
    prepared = std::move(geometry.snapshot);
    depthRanges = std::move(geometry.ranges);
    freePoints = std::move(geometry.viewable);
    geometryPoints = std::move(geometry.geometry);
    return true;
}

std::shared_ptr<const PointOverlayPresentation::Geometry> PreparedMeshSelection::copyGeometry(
        const Rasterization::SnapshotView& snapshot, std::vector<Mesh2DSelection::DepthRange> ranges) {
    auto geometry = prepareGeometry(binding, owner, snapshot, std::move(ranges));
    const auto points = geometry.geometry;
    return installGeometry(std::move(geometry)) ? points : nullptr;
}

void PreparedMeshSelection::prepareSelectedFrames(MeshSelectionGeometry::Links nextLinks,
                                                const MorphPosition& ownerMorph) {
    retainCoordinates = false;
    logical = library.getSelectedByType(binding.group);
    links = nextLinks;
    Mesh2DSelection::prepareSelectedFrames(moving, logical, dimensions, ownerMorph, links, envelope, reduction);
    ++counts.selectedFrameCopies;
}

void PreparedMeshSelection::clearSelectedFrames() {
    retainCoordinates = false;
    logical.clear();
    moving.clear();
}

SelectionTransform::Pivots PreparedMeshSelection::selectionPivots(const MorphPosition& ownerMorph) {
    return Mesh2DSelection::selectionPivots(library.getSelectedByType(binding.group), dimensions, ownerMorph,
            prepared.wrapsVertices(), envelope, reduction);
}

std::optional<SelectionGesture::HandleCapture> PreparedMeshSelection::captureHandle(GroupHandleFacts facts) {
    if (!storageCurrent() || !facts.collision || !facts.captureTarget) {
        return std::nullopt;
    }
    SelectionGesture::HandleCapture result;
    if (facts.retention == FrameRetention::Borrow) {
        result.borrowedFrames = &moving;
    } else {
        result.frames = moving;
    }
    result.pivots = facts.pivots;
    result.cornersStart = facts.cornersStart;
    result.captureTarget = std::move(facts.captureTarget);
    if (!facts.phaseLimits) {
        facts.phaseLimits = [limits = facts.xLimits](Vertex*, const Vertex2&, const SelectionGesture::Context&) {
            return limits;
        };
    }
    result.write = [dimensions = dimensions, collision = std::move(facts.collision),
                   xLimits = facts.xLimits, yLimits = facts.yLimits,
                   phase = std::move(facts.phaseLimits), enabled = std::move(facts.collisionEnabled)](
            std::vector<VertexFrame>& frames, const SelectionTransform::Frame& transform,
            const SelectionGesture::Context& context) {
        MeshSelectionTransform::Context edit {
            dimensions, frames, *collision,
            [&phase, &context](Vertex* vertex, const Vertex2& proposed) { return phase(vertex, proposed, context); },
            xLimits, yLimits, enabled && enabled()
        };
        return MeshSelectionTransform::apply(edit, transform);
    };
    return result;
}

SelectionGesture::Binding PreparedMeshSelection::selectionBinding(const MeshLibrary::LayerTarget& target,
        std::function<MorphPosition()> interactionMorph,
        std::function<std::optional<SelectionGesture::HandleCapture>()> handle) {
    return { target, owner,
        [this, morph = std::move(interactionMorph)](const SelectionGesture::Context& context, juce::Rectangle<int> bounds) {
            ++counts.marqueeQueries;
            if (dimensions.numHidden() == 0) {
                return MeshSelectionGeometry::pointsInBox(owner->getVerts(), dimensions, context.viewport, bounds);
            }
            return Mesh2DSelection::interceptsInBox(prepared.intercepts(), morph(), context.viewport, bounds,
                    [this](Vertex* vertex) { return indexOf(vertex); },
                    { [this](VertCube* cube) { return cubeIndexOf(cube) >= 0; },
                      [this](Vertex* vertex) { return indexOf(vertex) >= 0; } });
        }, std::move(handle)
    };
}

bool PreparedMeshSelection::storageCurrent() const {
    return library.isCurrentEditableMesh(binding, owner);
}

bool PreparedMeshSelection::retainCoordinatePreparation() {
    if (!storageCurrent()) {
        return false;
    }
    retainCoordinates = true;
    retainFramesForCurrentSelection();
    return true;
}

bool PreparedMeshSelection::retainsCoordinatePreparation(
        const std::vector<Mesh2DSelection::DepthRange>& ranges, MeshSelectionGeometry::Links nextLinks) const {
    return retainCoordinates && !rangesChanged(ranges) && !linksChanged(nextLinks);
}

VertexCoordinateEdits::Target PreparedMeshSelection::captureCoordinateTarget(Vertex* vertex) const {
    return storage.captureCoordinateTarget(binding, owner, vertex);
}

void PreparedMeshSelection::copySelectionCoordinates(bool includeLogical) {
    const auto& selected = library.getSelectedByType(binding.group);
    auto points = std::make_shared<PointOverlayPresentation::Points>();
    PointOverlayPresentation::copySelected(*points, selected, moving, dimensions, prepared.wrapsVertices());
    selectedPoints = std::move(points);
    if (includeLogical) {
        auto points = std::make_shared<PointOverlayPresentation::Points>();
        PointOverlayPresentation::copySelected(*points, selected, {}, dimensions, prepared.wrapsVertices());
        logicalPoints = std::move(points);
    }
    ++counts.selectionCopies;
}

void PreparedMeshSelection::retainFramesForCurrentSelection() {
    logical = library.getSelectedByType(binding.group);
}

std::shared_ptr<const PointOverlayPresentation::Selection> PreparedMeshSelection::publication(bool admitted) const {
    auto selection = std::make_shared<PointOverlayPresentation::Selection>();
    selection->selected = selectedPoints;
    if (admitted) {
        selection->current = PointOverlayPresentation::currentPoint(
                prepared.intercepts(), freePoints, hit.interceptIndex, hit.freeIndex, dimensions.numHidden() > 0);
    }
    return selection;
}

std::shared_ptr<const PointOverlayPresentation::Selection> PreparedMeshSelection::displaySelection(
        const PreparedGeometry& geometry) const {
    auto selection = std::make_shared<PointOverlayPresentation::Selection>();
    auto* liveLibrary = libraryLifetime.get();
    if (liveLibrary != nullptr && geometry.library.get() == liveLibrary && geometry.geometry
            && sameTarget(binding, geometry.target) && owner == geometry.expectedMesh && storageCurrent()) {
        selection->selected = selectedPoints;
        selection->current = PointOverlayPresentation::currentPoint(geometry.snapshot.intercepts(),
                geometry.viewable, hit.interceptIndex, hit.freeIndex, dimensions.numHidden() > 0);
    }
    return selection;
}

bool PreparedMeshSelection::locate(const Vertex2& world, const MeshSelectionGeometry::Viewport& viewport,
                                  const MorphPosition& interactionMorph) {
    ++counts.hitSearches;
    const auto result = Mesh2DSelection::locate({ owner->getVerts(), prepared.intercepts(), freePoints, dimensions,
            interactionMorph, viewport, prepared.paddingSize(),
            { [this](VertCube* cube) { return cubeIndexOf(cube) >= 0; },
              [this](Vertex* vertex) { return indexOf(vertex) >= 0; } } }, world, hit);
    hit = result.current;
    return result.changed;
}

Vertex* PreparedMeshSelection::fallback(const Vertex2& world, const MorphPosition& interactionMorph) {
    ++counts.hitSearches;
    return MeshSelectionGeometry::closestVertex(owner->getVerts(), dimensions, interactionMorph, world).vertex;
}

int PreparedMeshSelection::indexOf(Vertex* vertex) const {
    return storage.indexOf(vertex);
}

int PreparedMeshSelection::cubeIndexOf(VertCube* cube) const {
    return storage.cubeIndexOf(cube);
}

int PreparedMeshSelection::selectedIndex() const {
    const auto& selected = library.getSelectedByType(binding.group);
    return selected.empty() ? -1 : indexOf(selected.front());
}

bool PreparedMeshSelection::rangesChanged(const std::vector<Mesh2DSelection::DepthRange>& next) const {
    return !sameRanges(depthRanges, next);
}

bool PreparedMeshSelection::selectionChanged() const {
    return logical != library.getSelectedByType(binding.group);
}

bool PreparedMeshSelection::linksChanged(MeshSelectionGeometry::Links next) const {
    return links.time != next.time || links.red != next.red || links.blue != next.blue;
}

}
