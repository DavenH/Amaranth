#include <utility>

#include <Curve/Mesh/CollisionDetector.h>

#include "SurfaceSelectionFrames.h"

namespace CycleQt {

SurfaceSelectionFrames::SurfaceSelectionFrames(MeshLibrary& library, SessionHistory& history, VertexCoordinateEdits& edits) :
        m_library (library)
    ,   m_history (history)
    ,   m_edits   (edits) {
}

bool SurfaceSelectionFrames::setSurface(int group, const Dimensions& dimensions, bool wraps,
        bool envelope, int selectedGroup) {
    const SelectionGesture::Surface surface { group, dimensions, wraps, selectedGroup };
    if (!m_box) {
        m_box = std::make_unique<SelectionGesture>(m_library, m_history, m_edits, surface);
    } else if (!m_box->setSurface(surface)) {
        return false;
    }
    m_selectedGroup = selectedGroup;
    m_dimensions = dimensions;
    m_wraps = wraps;
    m_envelope = envelope;
    return true;
}

void SurfaceSelectionFrames::clear(bool resetBox) {
    m_xy.clear();
    m_horizontal.clear();
    m_all.clear();
    m_selected.clear();
    m_logical.reset();
    if (resetBox && m_box) {
        m_box->resetBox();
    }
}

void SurfaceSelectionFrames::clearSelection() {
    if (m_box) {
        m_box->clearSelection();
    }
    m_selected.clear();
    copyLogicalCoordinates();
}

void SurfaceSelectionFrames::prepare(Vertex* current, VertCube* cube, const MorphPosition& interaction,
                                    const MorphPosition& owner, MeshSelectionGeometry::Links links) {
    // Interactor3D inherits the original empty sliding-line query.
    Mesh2DSelection::prepareMovingFrames({ m_xy, m_horizontal, m_all }, cube, current, {},
            m_dimensions, interaction, [&](VertCube* parent, Vertex* vertex) {
                return MeshSelectionGeometry::linkedTargets(parent, vertex, m_dimensions, links);
            });
    prepareSelection(owner, links);
}

void SurfaceSelectionFrames::prepareSelection(const MorphPosition& owner, MeshSelectionGeometry::Links links) {
    prepareSelected(owner, links);
    m_pivots = Mesh2DSelection::selectionPivots(m_library.getSelectedByType(m_selectedGroup),
            m_dimensions, owner, m_wraps, m_envelope, m_reduction);
}

void SurfaceSelectionFrames::prepareSelected(const MorphPosition& owner, MeshSelectionGeometry::Links links) {
    Mesh2DSelection::prepareSelectedFrames(m_selected, m_library.getSelectedByType(m_selectedGroup),
            m_dimensions, owner, links, m_envelope, m_reduction);
    copyLogicalCoordinates();
}

SelectionGesture::Context SurfaceSelectionFrames::view(const PointInteractionContext& context, const Vertex2& world) {
    return { context.pointer.localPosition, world,
             { context.bounds, context.zoom, context.bounds.width, context.bounds.height },
             context.pointer.modifiers.isCommandDown(), context.pointer.modifiers.isAltDown() };
}

SelectionGesture::Binding SurfaceSelectionFrames::groupBinding(GroupBinding binding) {
    auto capture = [this, captureTarget = std::move(binding.captureTarget), collision = std::move(binding.collision),
                    dimensions = m_dimensions, yLimits = binding.yLimits, checkCollisions = binding.checkCollisions]()
            -> std::optional<SelectionGesture::HandleCapture> {
        if (!captureTarget || !collision) {
            return std::nullopt;
        }
        SelectionGesture::HandleCapture result;
        result.borrowedFrames = &m_selected;
        result.pivots = m_pivots;
        result.captureTarget = captureTarget;
        result.write = [dimensions, collision, yLimits, checkCollisions](std::vector<VertexFrame>& frames,
                const SelectionTransform::Frame& transform, const SelectionGesture::Context&) {
            MeshSelectionTransform::Context edit {
                dimensions, frames, *collision,
                [](Vertex*, const Vertex2&) { return juce::Range<float>(0.f, 1.f); },
                { 0.f, 1.f }, yLimits, checkCollisions && checkCollisions()
            };
            return MeshSelectionTransform::apply(edit, transform);
        };
        return result;
    };
    return { binding.target, binding.mesh, std::move(binding.hits), std::move(capture) };
}

bool SurfaceSelectionFrames::beginMarquee(GroupBinding binding,
                                         const PointInteractionContext& context, const Vertex2& world) {
    return m_box && m_box->beginMarquee(groupBinding(std::move(binding)), view(context, world));
}

bool SurfaceSelectionFrames::beginHandle(GroupBinding binding,
                                        const PointInteractionContext& context, const Vertex2& world, int edge) {
    return m_box && m_box->beginHandle(groupBinding(std::move(binding)), view(context, world), edge);
}

SelectionGesture::Movement SurfaceSelectionFrames::update(const PointInteractionContext& context, const Vertex2& world) {
    return m_box ? m_box->update(view(context, world)) : SelectionGesture::Movement {};
}

bool SurfaceSelectionFrames::seal() { return m_box && m_box->seal(); }

std::optional<SelectionGesture::Completion> SurfaceSelectionFrames::finish(bool inverse, bool refreshBounds) {
    return m_box ? m_box->finish(inverse, {}, refreshBounds) : std::nullopt;
}

void SurfaceSelectionFrames::retire(const MeshLibrary::LayerTarget& target) {
    if (m_box) {
        m_box->retire(target);
    }
}

bool SurfaceSelectionFrames::active() const { return m_box && m_box->active(); }
bool SurfaceSelectionFrames::boxing() const { return m_box && m_box->boxing(); }
bool SurfaceSelectionFrames::transforming() const { return m_box && m_box->transforming(); }

MeshSelectionTransform::Counts SurfaceSelectionFrames::operationCounts() const {
    return m_box ? m_box->operationCounts() : MeshSelectionTransform::Counts {};
}

std::size_t SurfaceSelectionFrames::indexVisits() const { return m_box ? m_box->indexVisits() : 0; }

void SurfaceSelectionFrames::refreshBounds(const PointInteractionContext& context, const Vertex2& world) {
    if (m_box) {
        m_box->refreshBox(view(context, world));
    }
}

void SurfaceSelectionFrames::viewChanged(const PointInteractionContext& context, const Vertex2& world) {
    if (m_box) {
        const auto input = view(context, world);
        if (m_box->viewExtentChanged(input.viewport)) {
            m_box->refreshBox(input);
        } else {
            m_box->retagView(input.viewport);
        }
    }
}

void SurfaceSelectionFrames::retagView(const PointInteractionContext& context) {
    if (m_box) {
        m_box->retagView({ context.bounds, context.zoom, context.bounds.width, context.bounds.height });
    }
}

MeshSelectionGeometry::SelectionHandle SurfaceSelectionFrames::handle(
        const PointInteractionContext& context, const Vertex2& world) {
    return m_box ? m_box->handle(view(context, world)) : MeshSelectionGeometry::SelectionHandle {};
}

bool SurfaceSelectionFrames::contains(const PointInteractionContext& context, const Vertex2& world) const {
    return m_box && m_box->contains(view(context, world));
}

void SurfaceSelectionFrames::retireElements(const std::unordered_set<Vertex*>& removed) {
    for (auto* frames : { &m_xy, &m_horizontal, &m_all, &m_selected }) {
        Mesh2DSelection::retireFrames(*frames, removed);
    }
}

void SurfaceSelectionFrames::copyLogicalCoordinates() {
    auto points = std::make_shared<PointOverlayPresentation::Points>();
    PointOverlayPresentation::copySelected(*points, m_library.getSelectedByType(m_selectedGroup), {}, m_dimensions, m_wraps);
    m_logical = std::move(points);
}

SelectionOverlayPresentation::State SurfaceSelectionFrames::overlay(int edge, bool mouseOver) const {
    return m_box ? m_box->overlay(m_logical, edge, mouseOver) : SelectionOverlayPresentation::State {};
}

}
