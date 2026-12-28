#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>

#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/PointListInteraction.h>
#include <Inter/MeshConnectedSelection.h>
#include <UI/Presentation/SelectionCursorPresentation.h>
#include <UI/Presentation/AxeOverlayPresentation.h>
#include <Inter/AxeToolInteraction.h>

#include "MeshPointHoverView.h"
#include "SurfaceTopology.h"
#include "MeshSurfaceOverlay.h"
#include "SurfaceSelectionFrames.h"
#include "SurfacePointDrag.h"
#include "VertexScalarContext.h"

class Settings;
class SingletonRepo;
class SynthAudioSource;

namespace CycleQt {

// Owns one surface's original selection frames and inspector identity. Shared
// cores decide selection and geometry; the session supplies source preparation
// and opposite-panel publication. Physical capture remains in the toolkit.
class SurfacePointSelection final {
    struct Lifetime;
    struct Continuation;

public:
    using Source = VertexScalarSource;

    using TopologyHooks = SurfaceTopology::Hooks;

    struct InteractionFacts {
        CollisionDetector::CollisionDim collisionDimension;
        std::function<void()> extraMouseUp;
        bool topologyAvailable { true };
        std::function<void()> scalarValueCompleted {};
    };

    // Gesture/topology work; inspector preparation stays in Source.
    struct InputPreparation {
        std::function<bool(bool)> raw;
        std::function<void(bool)> detail;
        // Per-adopt membership admission in addition to the broad surface capability.
        bool membershipAvailable {};
    };

    struct Counts {
        std::size_t selectionNotifications {};
        std::size_t focusNotifications {};
        std::size_t physicalReleases {};
        std::size_t fallbackSearches {};
        MeshConnectedSelection::Counts connected;
    };

    SurfacePointSelection(SingletonRepo& repo, SessionHistory& history, MeshSurfaceOverlay& surface,
                          std::function<MeshPointStorageView()> storage,
                          std::function<void()> opposite, std::function<void()> changed,
                          std::function<VertexCoordinateEdits::Target(Vertex*)> coordinateTarget,
                          std::function<bool(bool)> local,
                          std::function<void(const MeshLibrary::LayerTarget&, bool, bool, GraphicRefreshRoute)> edited,
                          TopologyHooks topology, InteractionFacts facts);
    ~SurfacePointSelection();
    SurfacePointSelection(const SurfacePointSelection&) = delete;
    SurfacePointSelection& operator=(const SurfacePointSelection&) = delete;

    void adopt(Source source, InputPreparation preparation);
    void membershipPublished();
    bool membershipPending() const;
    void observe(VertexScalarContext::Observer observer);
    void selectionChanged();
    void beforeTopology();
    void detaching(const std::vector<VertCube*>& cubes, const std::vector<Vertex*>& vertices);
    void retire();
    std::uint64_t press(const PointInteractionContext& input,
                        const std::function<void(std::uint64_t)>& accepted = {});
    bool release(const PointInteractionContext& input, std::uint64_t token);
    bool move(const PointInteractionContext& input, std::uint64_t token);
    void finish(std::uint64_t token);
    bool finishInput();
    void flushPending();
    bool restorationPending() const;
    bool prepareReplay();
    bool canEraseSelected() const;
    bool canExtrudeSelected() const;
    bool eraseSelected();
    bool connectSelected();
    bool extrudeSelected();
    bool ownsInput(std::uint64_t token) const;
    // LayerTarget is source identity; the toolkit capture serial owns event identity.
    // Call finishView only for the caller's current physical view capture.
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(const PointInteractionContext& input);
    bool viewTargetCurrent(const MeshLibrary::LayerTarget& target) const;
    bool viewPointer(const PointInteractionContext& input, const MeshLibrary::LayerTarget& target);
    void finishView();
    void viewChanged(const PointInteractionContext& context);
    // Only actual hover/entry marks over; captured motion retains the physical flag.
    void previewPointer(const PointInteractionContext& context, bool hovering = false);
    void hover(const PointInteractionContext& context);
    void leave();
    SelectionOverlayPresentation::State selectionOverlay() const;
    VertexScalarContext::Context context() const { return m_scalar.context(); }
    MeshSurfaceSelection::Current current() const;
    const SurfaceSelectionFrames& frames() const { return m_frames; }
    Counts operationCounts() const { return m_counts; }
    MeshPointDrag::Counts dragCounts() const { return m_drag.operationCounts(); }
    SelectionCursorPresentation::Kind cursor() const;
    std::optional<AxeOverlayPresentation::Line> axePreview() const;
    float axeRadius() const { return m_axeRadius; }
    std::optional<float> wheelAxe(float deltaY, bool smooth, bool shift, bool command);
    MeshPointMembership::Counts membershipCounts() const { return m_topology.operationCounts(); }

private:
    enum class TopologyCommand { Erase, Connect, Extrude };

    bool bound() const;
    bool topologyAvailable() const;
    bool changeSelectedTopology(TopologyCommand command);
    MeshSurfaceConnection::Context connectionContext() const;
    bool finishExtrusionSelection(const Continuation& continuation, std::vector<Vertex*> selected, bool accepted);
    bool finishConnectionSelection(const Continuation& continuation, bool clearCurrent, bool resetBox);
    bool acceptsPress(const PointInteractionContext& input) const;
    PointListInteraction::SelectorAction selectionAction(const PointInteractionContext& input, const Vertex2& world) const;
    bool focusAndLocate(const PointInteractionContext& input, const Continuation& continuation);
    MeshSelectionGeometry::Links links() const;
    bool prepareFrames();
    void prepareSelected();
    void refreshBounds();
    bool captureContext();
    bool notify(bool focus, const Continuation& continuation);
    std::optional<PointListInteraction::SelectorAction> preparePress(
            const PointInteractionContext& input, const Vertex2& world, const Continuation& continuation,
            const std::function<void(std::uint64_t)>& accepted);
    bool dispatchPress(const PointInteractionContext& input, const Vertex2& world, const Continuation& continuation,
                       const std::function<void(std::uint64_t)>& accepted);
    bool select(const PointInteractionContext& input, const Vertex2& world, const Continuation& continuation);
    bool clearSelection(const Continuation& continuation);
    bool selectConnected(const Continuation& continuation);
    bool captureAxe(const Vertex2& world, const Continuation& continuation);
    bool captureAxeInput(const std::vector<Vertex*>& selected, const Continuation& continuation);
    bool captureCreation(const Vertex2& world, const Continuation& continuation);
    bool captureCreationInput(const std::optional<MeshPointMembership::Created>& created,
                              const Continuation& continuation);
    void acceptedValue();
    MeshPointDrag::Context dragContext(const PointInteractionContext& input);
    SurfaceEditEffects::Source editSource() const;
    bool captureDrag(const Continuation& continuation,
                     MeshPointDrag::Origin origin = MeshPointDrag::Origin::Selection);
    bool captureGroup(bool marquee, const Continuation& continuation);
    bool moveGroup(const PointInteractionContext& input, const Continuation& continuation);
    bool finishGroup(const Continuation& continuation, bool physical);
    bool physicalRelease(const Continuation& continuation);
    bool captured() const;
    bool publishSelection(const Continuation& continuation);
    bool clearTopologySelection(const Continuation& continuation, bool resetBox = true, bool notifySelection = true);
    std::optional<SurfaceEditEffects::Completion> finishTopologyInput();
    static SurfaceTopology::View topologyView(const MeshPointMembership::Binding& binding,
                                              const Continuation& continuation);
    bool completeTopology(const MeshPointMembership::Binding& binding, bool forward, bool removal, bool initial,
                          const std::optional<SurfaceEditEffects::Completion>& input = {},
                          bool preserveInitialSelection = false);

    MeshLibrary& m_library;
    MorphPositioner& m_positioner;
    Settings& m_settings;
    SynthAudioSource& m_audio;
    SessionHistory& m_history;
    MeshSurfaceOverlay& m_surface;
    InteractionFacts m_interaction;
    VertexCoordinateEdits m_edits;
    SurfaceEditEffects m_effects;
    SurfaceSelectionFrames m_frames;
    SurfacePointDrag m_drag;
    SurfaceTopology m_topology;
    VertexScalarContextPublisher m_scalar;
    std::shared_ptr<CollisionDetector> m_collision;
    std::function<MeshPointStorageView()> m_storage;
    std::function<void()> m_opposite;
    std::function<void()> m_changed;
    std::function<VertexCoordinateEdits::Target(Vertex*)> m_coordinateTarget;
    std::function<bool(bool)> m_local;
    std::function<void(const MeshLibrary::LayerTarget&, bool, bool, GraphicRefreshRoute)> m_edited;
    std::shared_ptr<Lifetime> m_lifetime;
    MeshLibrary::LayerTarget m_target;
    int m_selectedGroup { -1 };
    Mesh* m_mesh {};
    Source m_source;
    InputPreparation m_inputPreparation;
    VertexScalarContext::Context m_viewContext;
    std::optional<PointInteractionContext> m_view;
    std::optional<PointInteractionContext> m_input;
    std::uint64_t m_token {};
    std::uint64_t m_nextToken {};
    int m_highlightEdge { -1 };
    bool m_mouseOver {};
    bool m_previewOver {};
    Vertex2 m_previewPointer;
    bool m_refreshOnClickRelease {};
    float m_axeRadius { AxeToolInteraction::defaultRadius };
    Counts m_counts;
};

}
