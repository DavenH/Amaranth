#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <App/EnvelopeGraphicSource.h>
#include <Inter/EnvelopeMarkerEditing.h>
#include <Inter/EnvelopePointConstraints.h>
#include <Inter/MeshSelectionGeometry.h>
#include <Inter/PointListInteraction.h>

#include "CurveReshapeGesture.h"
#include "MeshPointDrag.h"
#include "MeshPencil.h"
#include "PointInteractionContext.h"
#include "SelectionGesture.h"
#include "VertexScalarContext.h"

class CollisionDetector;
class Settings;
class SingletonRepo;
class MorphPositioner;

namespace CycleQt {

class MeshSelectionView;
class PreparedMeshSelection;

// Envelope source completion and inspector facets over one checked prepared
// selection. Physical input receipts and foreign publication stay with the host.
class EnvelopeEditSource final {
public:
    struct Markers {
        int loopIndex { -1 };
        int sustainIndex { -1 };
        bool loopApplicable {};
        bool loopSelected {};
        bool sustainSelected {};
    };

    struct Counts {
        std::size_t targetLookups {};
        std::size_t localPreparations {};
        std::size_t interceptCalculations {};
        std::size_t markerEvaluations {};
        std::size_t markerWrites {};
        std::size_t markerSelectionOwnerCopies {};
        EnvelopePointConstraints::Counts constraints;
        EnvelopeMarkerEditing::TopologyCounts topology;
    };

    struct Completion {
        bool valid {};
        bool prepared {};
        bool globalRefresh {};
        bool persisted {};
        EnvelopeMarkerEditing::Rejection rejection { EnvelopeMarkerEditing::Rejection::None };
    };

    EnvelopeEditSource(SingletonRepo& repo, PreparedMeshSelection& selection, MeshSelectionView& view,
                       const Dimensions& dimensions,
                       std::function<void()> quietSelectionCoordinates,
                       std::function<bool(const MeshLibrary::LayerTarget&)> persistentAccepted);
    ~EnvelopeEditSource();

    EnvelopeEditSource(const EnvelopeEditSource&) = delete;
    EnvelopeEditSource& operator=(const EnvelopeEditSource&) = delete;

    bool accepts(const EnvelopeGraphicSource::Publication& publication) const;
    void adoptPrepared(const EnvelopeGraphicSource::Publication& publication);
    void invalidate();
    void retire();
    bool bound() const;
    bool admitted() const;
    bool selectedAdmitted();
    std::shared_ptr<CollisionDetector> collider() const { return collision; }
    // Topology owners retain their existing write exclusion. Missing-marker
    // cleanup admits durable storage even when another source is displayed.
    bool beginTopology(const MeshLibrary::LayerTarget& target, Mesh* expected);
    bool pruneTopology(const MeshLibrary::LayerTarget& target, Mesh* expected);
    VertexScalarContext::Preparation prepareTopology(const MeshLibrary::LayerTarget& target, Mesh* expected);
    MeshSelectionGeometry::Links links() const;
    MorphPosition interactionMorph() const;
    bool checked(const MeshLibrary::LayerTarget& target, Mesh* expected) const;
    bool cubeAdmitted(const MeshLibrary::LayerTarget& target, Mesh* expected, VertCube* cube) const;
    Vertex* resolveVertex(const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex);
    std::function<Vertex*()> vertexResolver(const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex);
    VertexCoordinateEdits::Target coordinateTarget(const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex);
    MeshPointDrag::Binding dragBinding();
    MeshPointDrag::Context dragContext(const PointInteractionContext& context, Vertex2 world);
    MeshPencil::Binding pencilBinding();
    MeshPencil::Context pencilContext(const PointInteractionContext& context) const;
    SelectionGesture::Binding selectionBinding();
    bool readLatestPrepared();
    std::optional<CurveReshapeGesture::MovingTargets> reshapeTargets(const CurveReshapeGesture::Target& target,
            VertCube* cube, const PointInteractionContext& context, const Vertex2& world);

    const EnvelopeGraphicSource::Publication& publication() const { return prepared; }
    const Markers& markers() const { return markerState; }
    Counts operationCounts() const { return counts; }
    Rasterization::SamplerView sampler() const;
    PointListInteraction::Effects effects(PointListInteraction::Phase phase, bool changed,
                                          bool firstMove = false, bool loweredDetail = false) const;
    void detail(bool reduced);
    VertexScalarContext::Preparation prepare(const MeshLibrary::LayerTarget& target, Mesh* expected, bool globalRefresh);
    EnvelopeMarkerEditing::Sync completeValue(const MeshLibrary::LayerTarget& target, Mesh* expected,
                                             VertexValueBatch* applied = nullptr);
    EnvelopeMarkerEditing::SelectionFacts captureMarkerSelection(std::vector<VertCube*>& owners);
    Completion finishMarkers(const MeshLibrary::LayerTarget& target, Mesh* expected,
                             std::optional<EnvelopeMarkerEditing::SelectionFacts> selected = std::nullopt);
    Completion toggle(const MeshLibrary::LayerTarget& target, Mesh* expected, EnvelopeMarkerEditing::Marker marker);

    void observe(VertexScalarContext::Observer observer);
    void setEraseCommand(EraseSelectedCommand command);
    std::shared_ptr<const VertexScalarContext> captureContext();
    void prepareContext();
    void prepareContext(std::shared_ptr<const VertexScalarContext> context);
    void notify(bool focused = false) const;
    std::shared_ptr<const VertexScalarContext> scalarContext() const;

private:
    struct Lifetime;

    static bool current(const std::shared_ptr<Lifetime>& lifetime, std::uint64_t serial);
    void readIndices();
    juce::Range<float> phaseLimits(Vertex* vertex, bool alt, float xMaximum);
    std::optional<SelectionGesture::HandleCapture> captureSelection(
            const MeshLibrary::LayerTarget& target, Mesh* expected);

    MeshLibrary& library;
    Settings& settings;
    PreparedMeshSelection& selection;
    MeshSelectionView& view;
    const Dimensions& dimensions;
    MorphPositioner& positioner;
    EnvelopeGraphicSource graphics;
    std::function<void()> paintCoordinates;
    std::function<bool(const MeshLibrary::LayerTarget&)> accepted;
    std::shared_ptr<Lifetime> lifetime;
    std::shared_ptr<CollisionDetector> collision;
    VertexScalarContextPublisher scalar;
    EnvelopeGraphicSource::Publication prepared;
    Markers markerState;
    Counts counts;
    bool ready {};
};

}
