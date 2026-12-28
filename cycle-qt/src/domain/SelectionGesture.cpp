#include <algorithm>
#include <utility>

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "SelectionGesture.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

bool sameView(const MeshSelectionGeometry::Viewport& a, const MeshSelectionGeometry::Viewport& b) {
    return a.bounds.width == b.bounds.width && a.bounds.height == b.bounds.height
            && a.bounds.paddingLeft == b.bounds.paddingLeft && a.bounds.paddingRight == b.bounds.paddingRight
            && a.bounds.verticalPadding == b.bounds.verticalPadding && a.zoom == b.zoom
            && a.normalizationWidth == b.normalizationWidth && a.normalizationHeight == b.normalizationHeight;
}

}

struct SelectionGesture::Lifetime {
    SelectionGesture* owner {};
    std::uint64_t serial {};
};

SelectionGesture::SelectionGesture(MeshLibrary& library, SessionHistory& history,
        VertexCoordinateEdits& edits, Surface surface) :
        library  (library)
    ,   history  (history)
    ,   edits    (edits)
    ,   surface  (std::move(surface))
    ,   lifetime (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

SelectionGesture::~SelectionGesture() {
    lifetime->owner = nullptr;
    if (gesture) {
        retire(gesture->binding.target);
    }
}

bool SelectionGesture::bindGroup(int group) {
    if (active() || !juce::isPositiveAndBelow(group, library.getNumGroups())) {
        return false;
    }
    surface.group = group;
    box = {};
    view.reset();
    marquee.reset();
    boxTarget = {};
    return true;
}

bool SelectionGesture::setSurface(Surface next) {
    if (active() || ((next.group != surface.group || next.selectedGroup() != surface.selectedGroup())
            && !bindGroup(next.group))) {
        return false;
    }
    surface = std::move(next);
    return true;
}

bool SelectionGesture::current(const Binding& binding) const {
    return binding.target.group == surface.group && library.isCurrentEditableMesh(binding.target, binding.mesh);
}

bool SelectionGesture::beginMarquee(Binding binding, const Context& context) {
    if (active() || !current(binding) || !history.begin(*this)) {
        return false;
    }
    ensureView(context);
    ++lifetime->serial;
    gesture = Gesture { Kind::Marquee, std::move(binding), context, box };
    marquee = juce::Rectangle<float> {};
    return true;
}

bool SelectionGesture::captureFrames(Gesture& captured) {
    const auto prepared = captured.binding.handle ? captured.binding.handle() : std::nullopt;
    if (!prepared || frames(*prepared).empty() || !prepared->captureTarget || !prepared->write) {
        return false;
    }
    captured.handle = *prepared;
    for (const auto& frame : frames(captured.handle)) {
        ++visits;
        if (captured.checked.find(frame.vert) == captured.checked.end()) {
            const auto target = captured.handle.captureTarget(frame.vert);
            if (!target.resolve || target.resolve() != frame.vert) {
                return false;
            }
            captured.checked.emplace(frame.vert, target);
        }
    }
    return true;
}

std::vector<VertexFrame>& SelectionGesture::frames(HandleCapture& handle) {
    return handle.borrowedFrames != nullptr ? *handle.borrowedFrames : handle.frames;
}

const std::vector<VertexFrame>& SelectionGesture::frames(const HandleCapture& handle) {
    return handle.borrowedFrames != nullptr ? *handle.borrowedFrames : handle.frames;
}

bool SelectionGesture::preflight(const Gesture& captured) {
    const auto& selectedFrames = frames(captured.handle);
    return std::all_of(selectedFrames.begin(), selectedFrames.end(), [&](const VertexFrame& frame) {
        const auto found = captured.checked.find(frame.vert);
        return found != captured.checked.end() && found->second.resolve() == frame.vert;
    });
}

bool SelectionGesture::beginHandle(Binding binding, const Context& context, int edge) {
    if (active() || !current(binding) || !binding.handle || edge < 0 || edge > 4) {
        return false;
    }
    ensureView(context);
    if (!box.active || !box.valid) {
        return false;
    }
    Gesture captured { Kind::Handle, std::move(binding), context, box };
    captured.edge = edge;
    if (!captureFrames(captured)) {
        return false;
    }
    if (!edits.beginBatch({})) {
        return false;
    }
    ++lifetime->serial;
    gesture = std::move(captured);
    return true;
}

SelectionGesture::Movement SelectionGesture::update(const Context& context) {
    if (!gesture || gesture->completing || !current(gesture->binding)) {
        return {};
    }
    ensureView(context);
    return boxing() ? updateMarquee(context) : updateHandle(context);
}

bool SelectionGesture::seal() {
    if (!gesture || !current(gesture->binding)) {
        return false;
    }
    if (!gesture->completing && transforming() && !preflight(*gesture)) {
        return false;
    }
    gesture->completing = true;
    gesture->handle.borrowedFrames = nullptr;
    return true;
}

SelectionGesture::Movement SelectionGesture::updateMarquee(const Context& context) {
    const auto bounds = SelectionTransform::marquee(gesture->initial.pointer, context.pointer);
    auto hits = gesture->binding.hits ? gesture->binding.hits(context, bounds)
            : std::vector<MeshSelectionGeometry::VertexMatch> {};
    std::vector<Vertex*> vertices;
    vertices.reserve(hits.size());
    for (const auto& hit : hits) {
        vertices.push_back(hit.vertex);
    }
    const bool changed = SelectionTransform::mergeSelection(
            library.getSelectedByType(surface.selectedGroup()), vertices, context.command);
    gesture->selectionChanged |= changed;
    marquee = bounds.toFloat();
    refreshBox(context);
    return { true, false, std::exchange(gesture->firstMove, false), false, changed, std::move(hits), context.command };
}

SelectionGesture::Movement SelectionGesture::updateHandle(const Context& context) {
    if (!preflight(*gesture)) {
        return {};
    }
    const auto transform = SelectionTransform::frame(gesture->edge, context.command,
            gesture->initial.world, context.world, box.bounds, context.viewport, gesture->handle.pivots);
    auto result = gesture->handle.write(frames(gesture->handle), transform, context);
    if (!result.valid) {
        return {};
    }
    work.frameVisits += result.work.frameVisits;
    work.phaseQueries += result.work.phaseQueries;
    work.collisionChecks += result.work.collisionChecks;
    work.rollbackFrameVisits += result.work.rollbackFrameVisits;
    if (!result.packet.writes.empty() && !adoptApplied(result.packet)) {
        const auto retired = gesture->binding.target;
        retire(retired);
        return {};
    }
    if (gesture->edge == 4) {
        refreshBox(context);
    } else {
        const auto& corners = gesture->handle.cornersStart
                ? *gesture->handle.cornersStart : gesture->initialBox.corners;
        SelectionTransform::transformCorners(transform, corners.data(),
                box.corners.data(), box.corners.size(), context.viewport);
    }
    gesture->prepared |= result.prepareLocal;
    gesture->loweredDetail = result.loweredDetail;
    return { true, result.prepareLocal, std::exchange(gesture->firstMove, false), result.loweredDetail, false };
}

bool SelectionGesture::adoptApplied(const VertexValueBatch& packet) {
    if (transforming() && !gesture->completing && current(gesture->binding) && edits.adoptApplied(packet, [this](Vertex* vertex) {
            const auto found = gesture->checked.find(vertex);
            if (found != gesture->checked.end()) {
                return found->second;
            }
            return gesture->handle.captureTarget ? gesture->handle.captureTarget(vertex)
                                                : VertexCoordinateEdits::Target {};
        })) {
        return true;
    }
    const bool restored = packet.apply(VertexValueBatch::Direction::Inverse);
    jassert(restored);
    return false;
}

std::optional<SelectionGesture::Completion> SelectionGesture::finish(
        bool inverse, const std::optional<Context>& context, bool refreshBounds) {
    const auto held = lifetime;
    const auto serial = held->serial;
    if (!gesture) {
        return std::nullopt;
    }
    const auto binding = gesture->binding;
    const bool wasBoxing = boxing();
    const auto entries = history.operationCounts().entries;
    const auto writes = edits.operationCounts().writes;
    const bool requested = gesture->prepared;
    const auto initialBox = gesture->initialBox;
    const auto initial = gesture->initial;
    const auto finalView = context ? context : view;
    Completion result { binding, false, false, !wasBoxing && gesture->loweredDetail,
                        false, gesture->selectionChanged, !wasBoxing && requested, !gesture->firstMove };
    // Completion must not resume movement through a scope callback. The owner
    // seals borrowed frames before its physical release observers run.
    gesture->completing = true;
    const auto operation = history.operation();
    const auto currentCapture = [&] {
        return operation.valid() && held->owner != nullptr && held->serial == serial;
    };
    if (!currentCapture()) {
        return std::nullopt;
    }
    if (wasBoxing && inverse && current(binding)) {
        result.selectionChanged |= !library.getSelectedByType(surface.selectedGroup()).empty();
        library.getSelectedByType(surface.selectedGroup()).clear();
    }
    result.accepted = wasBoxing ? history.commit(*this, {}) : (inverse ? edits.cancel() : edits.commit());
    if (!currentCapture()) {
        return std::nullopt;
    }
    result.recorded = history.operationCounts().entries != entries;
    result.prepareLocal = !wasBoxing && result.accepted && (inverse
            ? edits.operationCounts().writes != writes : requested || result.recorded);
    if (!result.accepted) {
        if (wasBoxing) {
            history.end(*this);
        } else {
            edits.abandon(true);
        }
    }
    if (inverse && !wasBoxing && current(binding)) {
        box = initialBox;
        view = initial;
    } else if (refreshBounds && finalView) {
        refreshBox(*finalView);
    }
    ++held->serial;
    gesture.reset();
    marquee.reset();
    return result;
}

bool SelectionGesture::boxing() const { return gesture && gesture->kind == Kind::Marquee; }
bool SelectionGesture::transforming() const { return gesture && gesture->kind == Kind::Handle; }
const SelectionGesture::Binding* SelectionGesture::target() const {
    return gesture ? &gesture->binding : nullptr;
}

void SelectionGesture::retire(const MeshLibrary::LayerTarget& target) {
    const auto retired = target;
    if (gesture && sameTarget(gesture->binding.target, retired)) {
        ++lifetime->serial;
        if (boxing()) {
            history.end(*this);
        } else {
            edits.abandon(true);
        }
        gesture.reset();
        marquee.reset();
    }
    if (sameTarget(boxTarget, retired)) {
        box = {};
        view.reset();
    }
}

void SelectionGesture::retire() {
    ++lifetime->serial;
    gesture.reset();
    marquee.reset();
}

void SelectionGesture::clearSelection() {
    library.getSelectedByType(surface.selectedGroup()).clear();
    box = {};
    marquee.reset();
    if (gesture && !boxing()) {
        frames(gesture->handle).clear();
        gesture->prepared = false;
        gesture->loweredDetail = false;
    }
}

void SelectionGesture::deselectAll() {
    library.getSelectedByType(surface.selectedGroup()).clear();
    box = {};
    if (gesture && !boxing()) {
        frames(gesture->handle).clear();
    }
}

void SelectionGesture::resetBox() { box = {}; }

bool SelectionGesture::viewExtentChanged(const MeshSelectionGeometry::Viewport& viewport) const {
    if (!view) {
        return true;
    }
    auto cached = view->viewport;
    cached.zoom = viewport.zoom;
    return !sameView(cached, viewport);
}

void SelectionGesture::retagView(const MeshSelectionGeometry::Viewport& viewport) {
    if (!view) {
        view.emplace();
    }
    view->viewport = viewport;
}

void SelectionGesture::ensureView(const Context& context) {
    if (!view || !sameView(view->viewport, context.viewport)) {
        refreshBox(context);
    } else {
        view = context;
    }
}

void SelectionGesture::refreshBox(const Context& context) {
    auto& selected = library.getSelectedByType(surface.selectedGroup());
    box = MeshSelectionGeometry::selectionBox(selected, surface.dimensions, surface.wrapsPhase, context.viewport);
    if (!box.valid) {
        selected.clear();
        box = {};
    }
    if (box.active) {
        MeshSelectionGeometry::constrainSelectionCorners(box.corners.data(), box.corners.size(),
                context.viewport.normalizationWidth, context.viewport.normalizationHeight);
    }
    view = context;
    boxTarget = library.currentLayerTarget(surface.group);
}

MeshSelectionGeometry::SelectionHandle SelectionGesture::handle(const Context& context) {
    ensureView(context);
    return box.active ? MeshSelectionGeometry::selectionHandle(
            box.corners.data(), box.corners.size(), box.bounds, context.pointer.roundToInt())
            : MeshSelectionGeometry::SelectionHandle {};
}

bool SelectionGesture::contains(const Context& context) const {
    return box.active && box.bounds.contains(context.pointer.roundToInt());
}

SelectionOverlayPresentation::State SelectionGesture::overlay(
        std::shared_ptr<const PointOverlayPresentation::Points> selectedWorld, int highlightedEdge, bool mouseOver) const {
    SelectionOverlayPresentation::State result;
    result.selectedWorld = std::move(selectedWorld);
    result.marquee = marquee;
    result.highlightedEdge = highlightedEdge;
    result.mouseOver = mouseOver;
    if (box.active && view && library.isCurrentLayerTarget(boxTarget)) {
        SelectionOverlayPresentation::PixelCorners corners;
        corners.points = box.corners;
        corners.bounds = view->viewport.bounds;
        corners.zoom = view->viewport.zoom;
        result.transformedCorners = std::move(corners);
    } else {
        // Logical selection from an opposite panel must not manufacture bounds
        // before the original cached-box phase.
        result.selectedWorld.reset();
    }
    return result;
}

}
