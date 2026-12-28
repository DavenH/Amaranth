#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <Inter/PointListInteraction.h>
#include <UI/Presentation/PencilPathPresentation.h>
#include <UI/Presentation/SelectionCursorPresentation.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>

#include "PointInteractionContext.h"
#include "PointPointerFeedback.h"
#include "PreparedMeshSelection.h"

class MorphPositioner;
class Settings;
class SingletonRepo;

namespace CycleQt {

// One owning Time paint product and its retained pointer/box view. Storage and
// selection algorithms stay in PreparedMeshSelection and SelectionGesture.
class TimeAuthoredView final {
public:
    using Context = PointInteractionContext;

    struct Product {
        std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;
        std::shared_ptr<const PointOverlayPresentation::Selection> selection;
        std::shared_ptr<const SelectionOverlayPresentation::State> selectionOverlay;
        std::shared_ptr<const PencilPathPresentation::State> pencilPath;
        std::uint64_t geometryRevision {};
        std::uint64_t selectionRevision {};
        std::uint64_t gestureToken {};
        bool valid {};
        bool editing {};
        bool visible {};
        bool nearCurve {};
        bool leftEditingAvailable {};
        bool rightEditingAvailable {};
        SelectionCursorPresentation::Kind cursorKind { SelectionCursorPresentation::Kind::Cross };
        float outlineWidth { 1.f };
        int tool {};
        int pointSizeScale { 1 };
        float interceptScale { 1.f };
    };

    struct Publication {
        bool ready {};
        bool bound {};
        bool editing {};
        std::uint64_t token {};
        int tool {};
        std::shared_ptr<const PencilPathPresentation::State> pencilPath;
    };

    TimeAuthoredView(SingletonRepo& repo, SelectionGesture& selection);
    void bind(const MeshLibrary::LayerTarget& target, Mesh* mesh);
    void retire();
    bool geometryChanged(const Rasterization::SnapshotView& snapshot, bool bindingChanged) const;
    Product prepareDisplay(const MeshLibrary::LayerTarget& target, Mesh* mesh,
                           const Rasterization::SnapshotView& snapshot);
    std::optional<PreparedMeshSelection::PreparedGeometry> takeGeometry(
            const MeshLibrary::LayerTarget& target, Mesh* mesh, const Rasterization::SnapshotView& snapshot);
    void copyGeometry(const Rasterization::SnapshotView& snapshot,
                      std::optional<PreparedMeshSelection::PreparedGeometry> prepared = {});
    void discardDisplay();
    Product retainedDisplay(const MeshLibrary::LayerTarget& target, Mesh* mesh) const;
    bool presentationVisible() const;
    bool rangesChanged() const;
    std::vector<Mesh2DSelection::DepthRange> ranges() const;
    void setPrepared(bool prepared) { current.valid = prepared; }
    void publishSelection(bool admitted);
    void publish(Publication facts);

    Vertex2 worldPointer(const Context& context);
    bool locate(const Context& context, const MorphPosition& morph);
    bool locateLinked(const Vertex2& world, const MeshSelectionGeometry::Viewport& viewport, const MorphPosition& morph);
    void enter(const Context& context);
    bool hover(const Context& context, const MorphPosition& morph);
    void leave();
    PointListInteraction::SelectorAction action(const Context& context, bool selectWithRight);
    void suppressCurve() { nearCurve = false; }
    void setRightButton(bool right) { cursorRight = right; }
    void clearHighlight() { highlightedCorner = -1; }
    int highlightedEdge() const { return highlightedCorner; }
    void retainContext(const Context& context);
    void ensureView(const Context& context);
    void viewChanged(const Context& view, bool notifying);
    void refreshBox(const Context& context) const;
    SelectionGesture::Context selectionContext(const Context& context);
    bool viewPointer(const Context& context, bool admitted);

    PreparedMeshSelection& cache() { return points; }
    const PreparedMeshSelection& cache() const { return points; }
    const Product& product() const { return current; }
    const std::optional<Context>& context() const { return lastContext; }
    PointPointerFeedback& pointerFeedback() { return pointer; }
    const PointPointerFeedback& pointerFeedback() const { return pointer; }
    Vertex2 pointerPosition() const { return currentPointer; }

private:
    MeshLibrary& library;
    MorphPositioner& positioner;
    Settings& settings;
    SelectionGesture& selection;
    PreparedMeshSelection points;
    Product current;
    std::optional<PreparedMeshSelection::PreparedGeometry> displayGeometry;
    std::optional<Product> displayPaint;
    std::uint64_t geometrySerial {};
    std::uint64_t selectionSerial {};
    PointPointerFeedback pointer;
    Vertex2 currentPointer;
    std::optional<Context> input;
    std::optional<Context> lastContext;
    bool mouseOver {};
    bool nearCurve {};
    bool cursorRight {};
    int highlightedCorner { -1 };
    PointListInteraction::Modifiers cursorKeys;
};

}
