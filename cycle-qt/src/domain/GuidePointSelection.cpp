#include <algorithm>
#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/GuideCurveGraphicSource.h>
#include <Curve/Mesh/DepthVert.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MorphPositioner.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/PanelState.h>

#include "GuidePointSelection.h"

namespace CycleQt {
namespace {

const Dimensions dimensions(Vertex::Phase, Vertex::Amp);
constexpr int group = LayerGroups::GroupGuideCurve;

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

PointListInteraction::Modifiers modifiers(const PanelPointerEvent& event) {
    return { event.modifiers.isCommandDown(), event.modifiers.isShiftDown(), event.modifiers.isAltDown() };
}

}

GuidePointSelection::GuidePointSelection(MeshLibrary& library, MorphPositioner& positioner, double pointerPadding) :
        library    (library)
    ,   positioner (positioner)
    ,   padding    (pointerPadding) {
    // Original PanelState starts currentIcpt independently of its current vertex.
    hit.interceptIndex = 0;
}

VertexCoordinateEdits::Target GuidePointSelection::coordinateTarget(
        const MeshLibrary::LayerTarget& captured, int index, Vertex* vertex) {
    return { [this, captured, index, vertex] { return resolve(captured, index, vertex); },
             captured.layer, index, true };
}

Vertex* GuidePointSelection::resolve(const MeshLibrary::LayerTarget& binding, int index, const Vertex* expected) {
    ++counts.targetLookups;
    return library.resolveVertexTarget(binding, index, expected);
}

std::shared_ptr<const PointOverlayPresentation::Geometry> GuidePointSelection::copyGeometry(
        const Rasterization::SnapshotView& snapshot) {
    prepared = snapshot;
    auto geometry = std::make_shared<PointOverlayPresentation::Geometry>();
    PointOverlayPresentation::copyIntercepts(geometry->intercepts, prepared.intercepts());
    PointOverlayPresentation::interceptLine(geometry->line, prepared.intercepts(), false);
    counts.copiedPoints += geometry->intercepts.size() + geometry->line.size();
    ++counts.geometryCopies;
    return geometry;
}

std::shared_ptr<const PointOverlayPresentation::Selection> GuidePointSelection::publication(
        const std::vector<Vertex*>& vertices, bool copyCoordinates, bool hasGeometry) {
    if (copyCoordinates) {
        auto points = std::make_shared<PointOverlayPresentation::Points>();
        PointOverlayPresentation::copySelected(*points, vertices, {}, dimensions, false);
        selected = std::move(points);
        ++counts.selectionCopies;
    }
    auto result = std::make_shared<PointOverlayPresentation::Selection>();
    result->selected = selected;
    if (hasGeometry && hit.interceptIndex >= 0) {
        result->current = PointOverlayPresentation::currentPoint(prepared.intercepts(), {}, hit.interceptIndex, -1, false);
    }
    return result;
}

void GuidePointSelection::clear() {
    pointer.begin();
    collision.reset();
    clearCurrent();
    clearKnown();
    selected.reset();
}

void GuidePointSelection::clearCurrent() {
    hit.vertex = nullptr;
    hit.vertexIndex = -1;
}

Vertex2 GuidePointSelection::pointerWorld(const PointInteractionContext& context) {
    input = context;
    pointer.world = pointWorldPosition(context, { 0.f, 1.f });
    return pointer.world;
}

bool GuidePointSelection::viewPointer(const PointInteractionContext& context, bool admitted) {
    pointer.begin();
    if (!admitted) {
        return false;
    }
    pointerWorld(context);
    pointer.accept();
    return true;
}

SelectionGesture::Context GuidePointSelection::viewChanged(
        SelectionGesture& selection, const PointInteractionContext& changedView, bool notifying) {
    auto context = input.value_or(changedView);
    context.bounds = changedView.bounds;
    context.zoom = changedView.zoom;
    input = context;
    SelectionGesture::Context view { context.pointer.localPosition, pointer.world,
            { context.bounds, context.zoom, context.bounds.width, context.bounds.height },
            context.pointer.modifiers.isCommandDown(), context.pointer.modifiers.isAltDown() };
    if (notifying) {
        selection.refreshBox(view);
    } else {
        selection.retagView(view.viewport);
    }
    return view;
}

void GuidePointSelection::setCurrent(MeshSelectionGeometry::PointHit current) { hit = current; }

void GuidePointSelection::created(Vertex* vertex, int index) {
    hit.vertex = vertex;
    hit.vertexIndex = index;
}

bool GuidePointSelection::remember(Vertex* vertex, int index) {
    const auto target = library.currentLayerTarget(group);
    auto* mesh = library.getCurrentMesh(group);
    if (vertex == nullptr || mesh == nullptr || !library.isCurrentLayerTarget(target)
            || !juce::isPositiveAndBelow(index, mesh->getNumVerts())
            || mesh->getVerts()[static_cast<std::size_t>(index)] != vertex) {
        return false;
    }
    if (!sameTarget(knownTarget, target) || knownMesh != mesh) {
        clearKnown();
        knownTarget = target;
        knownMesh = mesh;
    }
    known[vertex] = index;
    return true;
}

void GuidePointSelection::forget(Vertex* vertex) { known.erase(vertex); }

bool GuidePointSelection::replaceKnown(Vertex* vertex, int index) {
    clearKnown();
    return remember(vertex, index);
}

void GuidePointSelection::clearKnown() {
    known.clear();
    knownTarget = {};
    knownMesh = nullptr;
}

void GuidePointSelection::retireKnown(const MeshLibrary::LayerTarget& target) {
    if (sameTarget(knownTarget, target)) {
        clearKnown();
    }
}

int GuidePointSelection::selectedIndex(const MeshLibrary::LayerTarget& target, Vertex* vertex) const {
    if (!sameTarget(knownTarget, target) || knownMesh == nullptr) {
        return -1;
    }
    const auto found = known.find(vertex);
    return found != known.end() ? found->second : -1;
}

std::shared_ptr<CollisionDetector> GuidePointSelection::collider() const {
    if (!collision) {
        collision = std::make_shared<CollisionDetector>(nullptr, CollisionDetector::Time);
    }
    return collision;
}

std::shared_ptr<const VertexScalarContext> GuidePointSelection::scalarContext(
        const MeshLibrary::LayerTarget& target, Mesh* mesh, GuideCurveGraphicSource& graphics,
        std::function<void()> acceptedValue) const {
    std::vector<VertexFrame> frames;
    VertCube::ReductionData reduction;
    const auto& logical = library.getSelectedByType(group);
    Mesh2DSelection::prepareSelectedFrames(frames, logical, dimensions,
            positioner.getMorphPosition(), {}, false, reduction);
    VertexScalarContext::Limits limits;
    limits.fill({ 0.f, 1.f });
    return VertexScalarContext::capture(target, mesh, logical, frames,
            [this, target](Vertex* vertex) { return selectedIndex(target, vertex); },
            VertexPropertySpec::pointList(), limits, false, false,
            [&graphics](bool reduced) { graphics.setParameterDetail(reduced); },
            [&graphics, target, mesh](bool persistentChanged) {
        if (persistentChanged) {
            const bool ready = graphics.prepareEditedTable(target, mesh);
            return VertexScalarContext::Preparation { ready, true };
        }
        const auto prepared = graphics.refreshBound();
        const bool ready = prepared.status == GuideCurveGraphicSource::Status::Ready
                || prepared.status == GuideCurveGraphicSource::Status::Empty;
        return VertexScalarContext::Preparation { ready, false };
    }, std::move(acceptedValue), {}, {}, {}, collider());
}

void GuidePointSelection::locateHover(const Mesh& mesh, const Vertex2& position) {
    ++counts.hitSearches;
    hit = MeshSelectionGeometry::pointListHit(mesh.getVerts(), prepared.intercepts(), position.x, Vertex::Phase, hit.vertex);
    if (prepared.intercepts().empty()) {
        const auto fallback = MeshSelectionGeometry::closestVertex(
                mesh.getVerts(), dimensions, positioner.getMorphPosition(), position);
        hit.vertex = fallback.vertex;
        hit.vertexIndex = fallback.index;
    }
}

void GuidePointSelection::hover(const Mesh& mesh, const Pointer& pointer, bool inSelection) {
    locateHover(mesh, pointer.world);
    withinReshape = MeshSelectionGeometry::curveProximity(
            prepared.waveX(), prepared.waveY(), pointer.world, pointer.viewport, inSelection).within();
}

PointListInteraction::SelectorFacts GuidePointSelection::selectorFacts(
        const Pointer& pointer, bool selectWithRight, bool highlightedCorner, bool inSelection) const {
    const auto& event = pointer.event;
    const auto pixel = event.localPosition.roundToInt();
    const bool vertexHit = hit.vertex != nullptr && MeshSelectionGeometry::vertexHit(
            { hit.vertex->values[Vertex::Phase], hit.vertex->values[Vertex::Amp] },
            { float(pixel.x), float(pixel.y) }, pointer.viewport);
    PointListInteraction::SelectorFacts facts;
    facts.left = event.leftButtonDown;
    facts.right = event.rightButtonDown;
    facts.middle = event.middleButtonDown;
    facts.modifiers = modifiers(event);
    facts.selectWithRight = selectWithRight;
    facts.withinReshape = withinReshape;
    facts.vertexHit = vertexHit;
    facts.highlightedCorner = highlightedCorner;
    facts.inSelection = inSelection;
    return facts;
}

MeshSelectionGeometry::VertexMatch GuidePointSelection::pressedPoint(const Mesh& mesh, const Vertex2& position) {
    if (hit.vertex != nullptr) {
        return { hit.vertex, hit.vertexIndex };
    }
    ++counts.hitSearches;
    return MeshSelectionGeometry::closestVertex(mesh.getVerts(), dimensions, positioner.getMorphPosition(), position);
}

MeshSelectionGeometry::PointHit GuidePointSelection::reshapeCandidate(const Mesh& mesh, const Vertex2& position) {
    ++counts.hitSearches;
    auto next = MeshSelectionGeometry::pointListHit(mesh.getVerts(), prepared.intercepts(), position.x, Vertex::Phase, hit.vertex);
    if (next.vertex == hit.vertex && next.vertexIndex < 0) {
        next.vertexIndex = hit.vertexIndex;
    }
    return next;
}

PointListInteraction::Selection GuidePointSelection::selectPressed(
        std::vector<Vertex*>& vertices, Vertex* vertex, bool shift) const {
    const auto chosen = PointListInteraction::selection(vertices, hit.vertex, vertex, shift);
    PointListInteraction::applySelection(vertices, chosen);
    return chosen;
}

void GuidePointSelection::locateAfterPress(const Mesh& mesh, const Vertex2& position, GuidePointDrag::Point moving) {
    ++counts.hitSearches;
    hit = MeshSelectionGeometry::pointListHit(mesh.getVerts(), prepared.intercepts(), position.x, Vertex::Phase, moving.vertex);
    if (hit.vertex == moving.vertex && hit.vertexIndex < 0) {
        hit.vertexIndex = moving.index;
    }
}

GuidePointDrag::Context GuidePointSelection::dragContext(
        const Pointer& pointer, const std::vector<Vertex*>& vertices, GuidePointDrag::Point current) const {
    return { pointer.world, pointer.grid, modifiers(pointer.event),
             pointer.event.leftButtonDown, pointer.event.rightButtonDown, vertices.size(),
             std::find(vertices.begin(), vertices.end(), current.vertex) != vertices.end(),
             pointer.viewport.zoom.xMaximum };
}

juce::Range<float> GuidePointSelection::phaseLimits(Vertex* vertex, bool adjacent, float maximum) const {
    return adjacent ? MeshSelectionGeometry::adjacentPhaseLimits(
            vertex, prepared.intercepts(), Vertex::Phase, maximum, { 0.f, 1.f }) : juce::Range<float>(0.f, 1.f);
}

juce::Range<float> GuidePointSelection::adjacentPhaseLimitsAt(Vertex* vertex, float phase, float maximum) const {
    return MeshSelectionGeometry::adjacentPhaseLimitsAt(vertex, prepared.intercepts(), phase, maximum, { 0.f, 1.f });
}

std::optional<SelectionGesture::HandleCapture> GuidePointSelection::captureSelection(const MeshLibrary::LayerTarget& captured) {
    SelectionGesture::HandleCapture result;
    std::vector<SelectionTransform::PivotPoint> pivots;
    for (auto* vertex : library.getSelectedByType(group)) {
        const Vertex2 position(vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]);
        result.frames.emplace_back(vertex, position);
        pivots.push_back(SelectionTransform::pivotPoint(position, false));
    }
    result.pivots = SelectionTransform::pivots(pivots);
    result.captureTarget = [this, captured](Vertex* vertex) {
        return coordinateTarget(captured, selectedIndex(captured, vertex), vertex);
    };
    result.write = [this](std::vector<VertexFrame>& frames, const SelectionTransform::Frame& transform,
                          const SelectionGesture::Context& context) {
        MeshSelectionTransform::Context edit { dimensions, frames, *collider(),
            [this, &context](Vertex* vertex, const Vertex2& proposed) {
                return context.alt && library.getSelectedByType(group).size() == 1
                        ? adjacentPhaseLimitsAt(vertex, proposed.x, context.viewport.zoom.xMaximum)
                        : juce::Range<float>(0.f, 1.f);
            }, { 0.f, 1.f }, { 0.f, 1.f }, false };
        return MeshSelectionTransform::apply(edit, transform);
    };
    return result;
}

SelectionGesture::Binding GuidePointSelection::selectionBinding(const MeshLibrary::LayerTarget& captured, Mesh* mesh) {
    return { captured, mesh,
        [mesh](const SelectionGesture::Context& input, juce::Rectangle<int> bounds) {
            return MeshSelectionGeometry::pointsInBox(mesh->getVerts(), dimensions, input.viewport, bounds);
        }, [this, captured] { return captureSelection(captured); }
    };
}

void GuidePointSelection::rememberHits(const std::vector<MeshSelectionGeometry::VertexMatch>& hits, bool removing) {
    for (const auto& hit : hits) {
        if (removing) {
            forget(hit.vertex);
        } else {
            remember(hit.vertex, hit.index);
        }
    }
}

}
