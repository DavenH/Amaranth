#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

#include <App/MeshDepthLineSource.h>
#include <App/SpectrumGraphicSource.h>
#include <Inter/MeshSelectionTransform.h>
#include <UI/Presentation/SelectionCursorPresentation.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>

#include "PointInteractionContext.h"
#include "PointPointerFeedback.h"
#include "MeshPointHoverView.h"
#include "MeshPointMembership.h"
#include "MeshPencil.h"
#include "PreparedMeshSelection.h"
#include "SpectrumAuthoredView.h"
#include "SpectrumEditSource.h"
#include "SpectrumPointDrag.h"
#include "VertexScalarContext.h"

class SingletonRepo;

namespace CycleQt {

class SessionHistory;

// One admitted Spectrum display/selection owner. Shared cores retain all hit,
// frame, path and inspector algorithms; toolkit consumers receive owning data.
class SpectrumPointSelection final {
public:
    using Context = PointInteractionContext;

    using Prepared = SpectrumEditSource::Prepared;

    struct Change {
        MeshLibrary::LayerTarget target;
        bool prepared {};
        bool globalRefresh {};
        bool selectionChanged {};
    };

    using Product = SpectrumAuthoredView::Product;
    using TopologyRetiring = std::function<void(const MeshPointMembership::Binding&)>;
    using BeforeDetaching = MeshPointMembership::BeforeDetaching;

    struct Counts : PreparedMeshSelection::Counts {
        MeshDepthLineSource::Counts depth;
        std::size_t publications {};
        std::size_t selectionNotifications {};
        std::size_t focusNotifications {};
        std::size_t boundPreparations {};
        std::size_t physicalReleases {};
        std::size_t audioEnablementRefreshes {};
        std::size_t deferredOppositeUpdates {};
        MeshPointDrag::Counts drag;
        std::size_t reshapeWrites {};
        MeshSelectionTransform::Counts group;
        std::size_t groupIndexVisits {};
        MeshPencil::Counts pencil;
        MeshPointMembership::Counts membership;
    };

    SpectrumPointSelection(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> completed,
                           std::function<bool()> opposite, TopologyRetiring topologyRetiring = {},
                           BeforeDetaching beforeDetaching = {});
    ~SpectrumPointSelection();
    SpectrumPointSelection(const SpectrumPointSelection&) = delete;
    SpectrumPointSelection& operator=(const SpectrumPointSelection&) = delete;

    void adoptPrepared(const Prepared& prepared, const std::function<bool()>& stillCurrent = {});
    Product preparePresentation(const Prepared& prepared);
    void discardPresentation();
    bool presentationVisible() const;
    void awaitPrepared();
    void refreshFacts();
    // Display preferences only; retain admitted source, selection and frames.
    void refreshPresentationMetadata();
    void viewChanged(const Context& context, bool notifying);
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
    void guidePublished(const MeshLibrary::LayerTarget& target, bool published, bool global);
    void envelopePublished(int group, bool global);
    void retire();
    void retire(int group);
    Product product() const;
    Counts operationCounts() const;
    PointPointerFeedback pointerFeedback() const;
    MeshPointHoverView hoverView() const;
    MeshPointStorageView storageView() const;
    bool locateLinked(const Vertex2& pointer, const MeshSelectionGeometry::Viewport& viewport);
    bool hover(const Context& context);
    void leave();
    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& accepted = {});
    bool release(const Context& context, std::uint64_t token);
    bool move(const Context& context, std::uint64_t token);
    bool finishInput(std::uint64_t token);
    bool eraseSelected();
    void flushPending();
    bool hasPendingUpdates() const;
    bool prepareReplay();
    SpectrumPointDrag::Frames movingFrames() const;
    bool ownsInput(std::uint64_t token) const;
    void setScalarObserver(VertexScalarContext::Observer observer);
    std::shared_ptr<const VertexScalarContext> scalarContext() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

}
