#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "EnvelopeEditSource.h"
#include "EnvelopeSelectionTypes.h"
#include "MeshPointMembership.h"
#include "MeshSelectionView.h"
#include "SelectionGesture.h"

class Settings;
class SingletonRepo;
class MorphPositioner;

namespace CycleQt {

class EnvelopeInput;
class EnvelopePencilController;
class EnvelopeTopology;

// One retained Envelope scene/source state. Input borrows this state; source
// admission, neutral history and numerical policy keep their existing owners.
class EnvelopeSelectionState final {
    struct Lifetime;

public:
    class Turn final {
    public:
        bool current() const;
        bool alive() const;

    private:
        friend class EnvelopeSelectionState;
        Turn(std::shared_ptr<Lifetime> lifetime, std::uint64_t serial);

        std::shared_ptr<Lifetime> lifetime;
        std::uint64_t serial;
    };

    struct PreparedUpdate {
        enum class Kind { Rejected, SameSnapshot, BoundSnapshot, Binding };

        bool retiresInput() const;

        Turn continuation;
        EnvelopeGraphicSource::Publication publication;
        Kind kind;
        Mesh* mesh {};
    };

    enum class FactsUpdate { Retained, RetireSource };

    EnvelopeSelectionState(SingletonRepo& repo, SessionHistory& history,
            std::function<void(const EnvelopeSelectionChange&)> completed,
            std::function<bool(const MeshLibrary::LayerTarget&)> accepted);
    ~EnvelopeSelectionState();

    Turn beginTurn();
    Turn currentTurn() const;
    void close();
    void shutdown();
    // Owning paint only; input/source/marker/scalar state is unchanged.
    std::optional<EnvelopeSelectionProduct> prepareDecoration(const EnvelopeGraphicSource::Publication& next);
    void discardDecoration();
    PreparedUpdate beginPreparedUpdate(const EnvelopeGraphicSource::Publication& next);
    bool applyPreparedUpdate(const PreparedUpdate& update, const std::function<bool()>& current = {});
    FactsUpdate refreshFacts(bool geometryCurrent = true);
    bool presentationVisible() const;
    void awaitPrepared();
    bool topologyAlias(const MeshPointMembership::Binding& binding) const;
    bool beginExternalTopology(const MeshPointMembership::Binding& binding);
    void externalTopologyStored(const MeshPointMembership::Binding& binding);
    void retireExternalCubes(const MeshPointMembership::Binding& binding, const std::vector<VertCube*>& cubes) const;
    void retireSource(const Turn& turn);
    bool prepareReplay();
    void synchronizeImplicitValue();

    EnvelopeSelectionProduct product() const;
    EnvelopeSelectionCounts operationCounts() const;
    PointPointerFeedback pointerFeedback() const;
    juce::String pointerCoordinates(const PointPointerFeedback& pointer) const;
    void directViewChanged(const PointInteractionContext& context);
    void notifyingViewChanged(const PointInteractionContext& context);
    void setScalarObserver(VertexScalarContext::Observer observer);
    void setEraseCommand(EraseSelectedCommand command);
    std::shared_ptr<const VertexScalarContext> scalarContext() const;

private:
    friend class EnvelopeInput;
    friend class EnvelopePencilController;
    friend class EnvelopeTopology;

    struct CoordinateRelease {
        bool prepareLocal {};
        bool releaseIntent {};
        bool loweredDetail {};
        bool recorded {};
    };

    static bool sameTarget(const MeshLibrary::LayerTarget& first, const MeshLibrary::LayerTarget& second);
    bool bound() const;
    bool admitted() const;
    bool prepareTopologyBinding(const MeshPointMembership::Binding& binding, bool interactive);
    void clearTopologyInteraction();
    bool prepareReplay(const std::optional<VertexCoordinateEdits::Target>& replayed);
    void clearBinding();
    void copySelection();
    void prepareFrames();
    void copyPreparedGeometry(bool framesChanged);
    void installPreparedGeometry(const Rasterization::SnapshotView& snapshot,
                                 std::vector<Mesh2DSelection::DepthRange> ranges);
    bool publishContext(std::shared_ptr<const VertexScalarContext> context, bool focused, const Turn& turn);
    std::shared_ptr<const VertexScalarContext> clickReleaseContext();
    bool applyPhase(const MeshLibrary::LayerTarget& target, Mesh* mesh,
                    const PointListInteraction::Effects& phase);
    EnvelopeSelectionChange completeCoordinateRelease(const MeshLibrary::LayerTarget& target, Mesh* mesh,
            const CoordinateRelease& release, bool physicalRelease);
    bool toggleMarker(const MeshLibrary::LayerTarget& target, Mesh* mesh,
                      EnvelopeMarkerEditing::Marker marker, const Turn& turn);
    std::optional<EnvelopeSelectionChange> finishMarkers(const MeshLibrary::LayerTarget& target, const Turn& turn);
    void report(EnvelopeMarkerEditing::Rejection rejection);

    MeshLibrary& library;
    Settings& settings;
    MorphPositioner& positioner;
    juce::CriticalSection& audio;
    SingletonRepo& repository;
    SessionHistory& history;
    const Dimensions dimensions;
    std::shared_ptr<Lifetime> lifetime;
    VertexCoordinateEdits coordinates;
    PreparedMeshSelection cache;
    SelectionGesture selection;
    MeshSelectionView view;
    EnvelopeEditSource source;
    std::function<void(const EnvelopeSelectionChange&)> completed;
    mutable std::shared_ptr<const SelectionOverlayPresentation::State> selectionOverlay;
    std::optional<PreparedMeshSelection::PreparedGeometry> decoration;
    std::uint64_t geometryRevision {};
    std::uint64_t selectionRevision {};
    bool factsPending {};
};

}
