#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <App/TimeGraphicSource.h>
#include <UI/Presentation/PointOverlayPresentation.h>
#include <UI/Presentation/SelectionCursorPresentation.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>
#include <Inter/MeshSelectionTransform.h>

#include "TimeAuthoredView.h"
#include "PointInteractionContext.h"
#include "PointPointerFeedback.h"
#include "MeshPointDrag.h"
#include "MeshPointMembership.h"
#include "MeshPencil.h"
#include "MeshPointHoverView.h"
#include "VertexScalarContext.h"

class SingletonRepo;

namespace CycleQt {

// Editing over the existing prepared authored Time role. Toolkit consumers
// receive owning paint facts and never retain mesh or rasterizer pointers.
class TimePointEditor final {
public:
    using Context = PointInteractionContext;
    // Quiet captured-binding retirement before membership writes, including replay.
    // It must not publish, prepare a source or start another command.
    using TopologyRetiring = std::function<void(const MeshPointMembership::Binding&)>;
    using BeforeDetaching = MeshPointMembership::BeforeDetaching;

    using Product = TimeAuthoredView::Product;

    struct Change {
        MeshLibrary::LayerTarget target;
        bool prepared {};
        bool globalRefresh {};
    };

    struct Counts : PreparedMeshSelection::Counts {
        std::size_t targetLookups {};
        std::size_t reshapeWrites {};
        std::size_t boundPreparations {};
        std::size_t selectionVisits {};
        MeshSelectionTransform::Counts group;
        MeshPointDrag::Counts drag;
        MeshPointMembership::Counts membership;
        MeshPencil::Counts pencil;
    };

    TimePointEditor(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> changed,
                    std::function<void(const MeshLibrary::LayerTarget&, int)> selectionChanged,
                    TopologyRetiring topologyRetiring = {}, BeforeDetaching beforeDetaching = {});
    ~TimePointEditor();

    TimePointEditor(const TimePointEditor&) = delete;
    TimePointEditor& operator=(const TimePointEditor&) = delete;

    // Called only with the settled authored producer's admission status.
    void refresh(TimeGraphicSource::Status status);
    Product prepareDisplay(const TimeGraphicSource::Publication& publication);
    bool presentationVisible() const;
    void awaitPrepared();
    void refreshFacts();
    // Display preferences only; retain admitted source, selection and frames.
    void refreshPresentationMetadata();
    // Opposite local repaint: selected paint only, with retained frames/context.
    void refreshLinkedSelection();
    // Arm before a foreign coordinate edit prepares the shared raw source.
    // Later same-binding publications retain this view's frames and scalar packet.
    bool retainCoordinatePreparation();
    // Quiet reciprocal topology cleanup; owning paint waits for its successor.
    bool beginExternalTopology(const MeshPointMembership::Binding& binding);
    void externalTopologyStored(const MeshPointMembership::Binding& binding);
    void retireExternalCubes(const MeshPointMembership::Binding& binding, const std::vector<VertCube*>& cubes);
    VertexCoordinateEdits::Target captureCoordinateTarget(Vertex* vertex) const;
    Product product() const;
    PointPointerFeedback pointerFeedback() const;
    MeshPointHoverView hoverView() const;
    MeshPointStorageView storageView() const;
    bool locateLinked(Vertex2 pointer, const MeshSelectionGeometry::Viewport& viewport);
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
    bool finishInput();
    bool prepareReplay();
    bool editing() const;
    void setScalarObserver(VertexScalarContext::Observer observer);
    std::shared_ptr<const VertexScalarContext> scalarContext() const;
    bool clearSelection();
    bool deselectAll();
    bool eraseSelected();
    bool canEraseSelected() const;
    void retire();

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

}
