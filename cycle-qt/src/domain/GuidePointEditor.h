#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <App/MeshLibrary.h>
#include <UI/Presentation/PointOverlayPresentation.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>
#include <UI/Presentation/SelectionCursorPresentation.h>

#include "PointInteractionContext.h"
#include "PointPointerFeedback.h"
#include "VertexScalarContext.h"

class GuideCurveGraphicSource;
class SingletonRepo;

namespace PencilPathPresentation {
struct State;
}

namespace CycleQt {

class SessionHistory;

// Owns Guide point targets and semantic edits. Toolkit capture and projection
// consume owning numeric publications; they never retain mesh or vertex pointers.
class GuidePointEditor final {
public:
    using Context = PointInteractionContext;

    struct Product {
        std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;
        std::shared_ptr<const PointOverlayPresentation::Selection> selection;
        std::shared_ptr<const SelectionOverlayPresentation::State> selectionOverlay;
        std::shared_ptr<const PencilPathPresentation::State> pencilPath;
        int tool {};
        SelectionCursorPresentation::Kind cursorKind { SelectionCursorPresentation::Kind::Cross };
        std::uint64_t geometryRevision {};
        std::uint64_t selectionRevision {};
        std::uint64_t gestureToken {};
        bool valid {};
        bool editing {};
        bool visible {};
        bool nearCurve {};
        float outlineWidth { 1.f };
        int pointSizeScale { 1 };
        float interceptScale { 1.f };
    };

    struct Change {
        MeshLibrary::LayerTarget target;
        bool prepared {};
        bool globalRefresh {};
    };

    struct Counts {
        std::size_t geometryCopies {};
        std::size_t copiedPoints {};
        std::size_t selectionCopies {};
        std::size_t hitSearches {};
        std::size_t targetLookups {};
        std::size_t coordinateWrites {};
        std::size_t indexVisits {};
        std::size_t pathCopies {};
        std::size_t copiedPathPoints {};
        std::size_t pencilFits {};
        std::size_t pencilPointVisits {};
    };

    GuidePointEditor(SingletonRepo& repo, SessionHistory& history,
                     GuideCurveGraphicSource& graphics, std::function<void(const Change&)> publish);
    ~GuidePointEditor();

    GuidePointEditor(const GuidePointEditor&) = delete;
    GuidePointEditor& operator=(const GuidePointEditor&) = delete;

    // Reads the existing prepared selected FX role; it never evaluates a curve.
    void refresh();
    // Display preferences only; retain admitted source, selection and frames.
    void refreshPresentationMetadata();
    Product product() const;
    PointPointerFeedback pointerFeedback() const;
    double pointerPadding() const;
    std::optional<MeshLibrary::LayerTarget> captureViewTarget(const Context& context);
    bool isViewTargetCurrent(const MeshLibrary::LayerTarget& target) const;
    bool viewPointer(const Context& context, const MeshLibrary::LayerTarget& target);
    void directViewChanged(const Context& context);
    void notifyingViewChanged(const Context& context);
    Counts operationCounts() const;
    bool hover(const Context& context);
    void leave();
    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& onAccepted = {});
    bool drag(const Context& context);
    bool release(const Context& context);
    bool cancel();
    bool escape();
    bool deselectAll();
    bool finish();
    bool eraseSelected();
    bool canEraseSelected() const;
    bool selectTool(int tool);
    bool editing() const;
    void setScalarObserver(VertexScalarContext::Observer observer);
    std::shared_ptr<const VertexScalarContext> scalarContext() const;
    // Retire held input while the captured storage is still alive. Replacement
    // does not inverse-edit an obsolete mesh or prepare a discarded Guide table.
    void retire(const MeshLibrary::LayerTarget& target);
    // Called after session history replay; prepares only the captured Guide.
    bool prepareReplay();

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

}
