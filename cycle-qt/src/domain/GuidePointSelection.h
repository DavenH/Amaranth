#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Inter/MeshSelectionGeometry.h>
#include <Inter/PointListInteraction.h>
#include <UI/Panels/PanelHostContext.h>
#include <UI/Presentation/PointOverlayPresentation.h>

#include "GuidePointDrag.h"
#include "VertexScalarContext.h"
#include "SelectionGesture.h"
#include "PointPointerFeedback.h"
#include "PointInteractionContext.h"

class Mesh;
class MorphPositioner;
class GuideCurveGraphicSource;

namespace CycleQt {

// Cached current-point facts and quiet point selection against one prepared
// Guide publication. The parent retains target admission and gesture ownership.
class GuidePointSelection final {
public:
    struct Pointer {
        PanelPointerEvent event;
        Vertex2 world;
        MeshSelectionGeometry::Viewport viewport;
        PointListInteraction::Grid grid;
    };

    struct Counts {
        std::size_t geometryCopies {};
        std::size_t copiedPoints {};
        std::size_t selectionCopies {};
        std::size_t hitSearches {};
        std::size_t targetLookups {};
    };

    GuidePointSelection(MeshLibrary& library, MorphPositioner& positioner, double pointerPadding);

    VertexCoordinateEdits::Target coordinateTarget(const MeshLibrary::LayerTarget& captured, int index, Vertex* vertex);
    std::shared_ptr<const PointOverlayPresentation::Geometry> copyGeometry(const Rasterization::SnapshotView& prepared);
    std::shared_ptr<const PointOverlayPresentation::Selection> publication(
            const std::vector<Vertex*>& selected, bool copyCoordinates, bool hasGeometry);
    void clear();
    void clearCurrent();
    void setCurrent(MeshSelectionGeometry::PointHit current);
    void created(Vertex* vertex, int index);
    bool remember(Vertex* vertex, int index);
    void forget(Vertex* vertex);
    bool replaceKnown(Vertex* vertex, int index);
    void clearKnown();
    void retireKnown(const MeshLibrary::LayerTarget& target);
    int selectedIndex(const MeshLibrary::LayerTarget& target, Vertex* vertex) const;
    std::shared_ptr<CollisionDetector> collider() const;
    SelectionGesture::Binding selectionBinding(const MeshLibrary::LayerTarget& target, Mesh* mesh);
    void rememberHits(const std::vector<MeshSelectionGeometry::VertexMatch>& hits, bool removing);
    std::shared_ptr<const VertexScalarContext> scalarContext(
            const MeshLibrary::LayerTarget& target, Mesh* mesh, GuideCurveGraphicSource& graphics,
            std::function<void()> acceptedValue = {}) const;
    void locateHover(const Mesh& mesh, const Vertex2& position);
    void hover(const Mesh& mesh, const Pointer& pointer, bool inSelection);
    PointListInteraction::SelectorFacts selectorFacts(
            const Pointer& pointer, bool selectWithRight, bool highlightedCorner, bool inSelection) const;
    MeshSelectionGeometry::VertexMatch pressedPoint(const Mesh& mesh, const Vertex2& position);
    MeshSelectionGeometry::PointHit reshapeCandidate(const Mesh& mesh, const Vertex2& position);
    PointListInteraction::Selection selectPressed(std::vector<Vertex*>& selected, Vertex* vertex, bool shift) const;
    void locateAfterPress(const Mesh& mesh, const Vertex2& position, GuidePointDrag::Point moving);
    GuidePointDrag::Context dragContext(const Pointer& pointer, const std::vector<Vertex*>& selected,
                                       GuidePointDrag::Point current) const;
    juce::Range<float> phaseLimits(Vertex* vertex, bool adjacent, float maximum) const;
    juce::Range<float> adjacentPhaseLimitsAt(Vertex* vertex, float phase, float maximum) const;
    void suppressReshape() { withinReshape = false; }
    Vertex2 pointerWorld(const PointInteractionContext& context);
    bool viewPointer(const PointInteractionContext& context, bool admitted);
    SelectionGesture::Context viewChanged(SelectionGesture& selection, const PointInteractionContext& context, bool notifying);

    const Rasterization::SnapshotView& snapshot() const { return prepared; }
    const MeshSelectionGeometry::PointHit& current() const { return hit; }
    const std::shared_ptr<const PointOverlayPresentation::Points>& selectedWorld() const { return selected; }
    bool nearCurve() const { return withinReshape; }
    Counts operationCounts() const { return counts; }
    PointPointerFeedback& pointerFeedback() { return pointer; }
    const PointPointerFeedback& pointerFeedback() const { return pointer; }
    double pointerPadding() const { return padding; }

private:
    Vertex* resolve(const MeshLibrary::LayerTarget& binding, int index, const Vertex* expected);
    std::optional<SelectionGesture::HandleCapture> captureSelection(const MeshLibrary::LayerTarget& target);

    MeshLibrary& library;
    MorphPositioner& positioner;
    double padding {};
    Rasterization::SnapshotView prepared;
    MeshSelectionGeometry::PointHit hit;
    std::shared_ptr<const PointOverlayPresentation::Points> selected;
    MeshLibrary::LayerTarget knownTarget;
    Mesh* knownMesh {};
    std::unordered_map<Vertex*, int> known;
    mutable std::shared_ptr<CollisionDetector> collision;
    Counts counts;
    bool withinReshape {};
    PointPointerFeedback pointer;
    std::optional<PointInteractionContext> input;
};

}
