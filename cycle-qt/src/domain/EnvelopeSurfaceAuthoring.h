#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <App/EnvelopeGraphicSource.h>
#include <UI/AsyncUIUpdateIntent.h>

#include "MeshPointStorage.h"
#include "MeshSurfaceOverlay.h"
#include "SurfacePointSelection.h"

class MorphPositioner;
class Settings;
class SingletonRepo;

namespace CycleQt {

// Session-owned E3 display and authoring composition. Shared surface/selection
// cores own geometry and interaction; the numeric owner supplies actual raw work.
class EnvelopeSurfaceAuthoring final {
public:
    using Ready = std::function<bool()>;
    using Raw = std::function<std::shared_ptr<const void>(bool)>;
    using Invalidate = std::function<void()>;
    using Construction = std::function<std::optional<Rasterization::SnapshotView>(
            const MeshLibrary::LayerTarget&, const Mesh*)>;
    using Edited = std::function<void(const MeshLibrary::LayerTarget&, bool, bool, GraphicRefreshRoute,
                                     const std::shared_ptr<const void>&)>;

    EnvelopeSurfaceAuthoring(SingletonRepo& repo, SessionHistory& history, std::function<void()> paint,
                             std::function<void()> selectionChanged, Edited edited,
                             std::function<void()> scalarValueCompleted = {},
                             SurfacePointSelection::TopologyHooks companionTopology = {});
    ~EnvelopeSurfaceAuthoring();
    EnvelopeSurfaceAuthoring(const EnvelopeSurfaceAuthoring&) = delete;
    EnvelopeSurfaceAuthoring& operator=(const EnvelopeSurfaceAuthoring&) = delete;

    int currentGroup() const;
    bool admitted() const;
    bool inputReady() const;
    bool restorationPending() const;
    bool prepare(int primary);
    void setPreparation(Ready ready, Raw raw, Invalidate invalidate = {}, Construction construction = {});
    void clearPendingDetail();
    void awaitPrepared();
    void awaitStorageChange();
    bool beforeMeshReplacement(const MeshLibrary::LayerTarget& target, const Mesh& incoming);
    bool beforeMeshRemoval(const MeshLibrary::LayerTarget& target, const Mesh& durable);
    bool beforeTopology(const MeshLibrary::LayerTarget& target, Mesh* mesh);
    void detaching(const MeshLibrary::LayerTarget& target, const std::vector<VertCube*>& cubes,
                   const std::vector<Vertex*>& vertices);
    void refreshSelection(bool coordinatesChanged);
    void setMouseOver(bool mouseOver);
    bool guideAffectsPaths(int channel) const;
    void observe(VertexScalarContext::Observer observer);
    const SurfacePointSelection& selection() const { return m_selection; }
    std::uint64_t press(const PointInteractionContext& input,
                        const std::function<void(std::uint64_t)>& accepted = {});
    bool release(const PointInteractionContext& input, std::uint64_t token);
    bool move(const PointInteractionContext& input, std::uint64_t token);
    void finish(std::uint64_t token);
    bool finishInput();
    bool ownsInput(std::uint64_t token) const;
    void flushPending();
    bool prepareReplay();
    bool eraseSelected();
    bool connectSelected();
    bool extrudeSelected();
    void hover(const PointInteractionContext& input);
    void leave();
    void previewPointer(const PointInteractionContext& context, bool hovering = false);
    std::optional<AxeOverlayPresentation::Line> axePreview() const;
    float axeRadius() const { return m_selection.axeRadius(); }
    std::optional<float> wheelAxe(float deltaY, bool smooth, bool shift, bool command);
    void viewChanged(const PointInteractionContext& input);
    std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> captureView(const PointInteractionContext& input);
    bool viewTargetCurrent(const MeshLibrary::LayerTarget& target) const;
    bool viewPointer(const PointInteractionContext& input, const MeshLibrary::LayerTarget& target);
    void finishView();
    void retireInput();
    void retire();
    Vertex2 pointer() const { return m_overlay.pointer(); }
    MeshSurfaceOverlay::Product product() const;
    MeshSurfaceOverlay::Counts operationCounts() const;
    std::size_t vertexIndexVisits() const { return m_vertexIndexVisits; }

private:
    bool admitted(const MeshLibrary::LayerTarget& target, const Mesh* mesh) const;
    Mesh* currentDurableMesh(const MeshLibrary::LayerTarget& target) const;
    bool inputCurrent() const;
    std::optional<SurfaceTopology::Candidate> constructionSource(const MeshPointMembership::Binding& binding);
    SurfacePointSelection::TopologyHooks topologyHooks(SurfacePointSelection::TopologyHooks companion);
    MeshPointMembership::Preparation beginTopology(const MeshPointMembership::Binding& binding,
            bool interactive, const MeshPointMembership::Before& before);
    void topologyStored(const MeshPointMembership::Binding& binding);
    MeshSurfaceOverlay::Facts facts(int primary) const;
    SurfacePointSelection::Source scalarSource();
    SurfacePointSelection::InputPreparation inputPreparation();
    bool prepareRaw(bool restoring);
    bool prepareLocal();
    VertexScalarContext::Preparation prepareGain(bool ending);
    void detail(bool reduced);
    void selected();

    SingletonRepo& m_repo;
    MeshLibrary& m_library;
    MorphPositioner& m_positioner;
    Settings& m_settings;
    EnvelopeGraphicSource m_graphics;
    std::shared_ptr<bool> m_alive { std::make_shared<bool>(true) };
    std::shared_ptr<bool> m_binding { std::make_shared<bool>(false) };
    MeshSurfaceOverlay m_overlay;
    MeshPointStorage m_storage;
    SurfacePointSelection m_selection;
    MeshLibrary::LayerTarget m_storageTarget;
    Mesh* m_storageMesh {};
    int m_primary { Vertex::Time };
    std::size_t m_vertexIndexVisits {};
    AsyncUIUpdateIntent m_detail;
    Ready m_ready;
    Raw m_raw;
    Construction m_construction;
    std::shared_ptr<const void> m_rawProduct;
    Invalidate m_invalidate;
    std::function<void()> m_paint;
    std::function<void()> m_selectionChanged;
};

}
