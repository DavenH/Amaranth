#include <unordered_set>
#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/EnvelopeMeshChooserSession.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/MorphPositioner.h>
#include <UI/Presentation/EnvelopeSurfacePresentation.h>
#include <Util/CycleEnums.h>

#include "EnvelopeSurfaceAuthoring.h"

namespace CycleQt {
namespace {

constexpr auto completionRoute = GraphicRefreshRoute::EnvelopeDelegate;

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

bool supportsAuthoringGroup(int group) {
    return group == LayerGroups::GroupVolume || group == LayerGroups::GroupPitch
            || group == LayerGroups::GroupScratch;
}

}

EnvelopeSurfaceAuthoring::EnvelopeSurfaceAuthoring(SingletonRepo& repo, SessionHistory& history,
        std::function<void()> paint, std::function<void()> selectionChanged, Edited edited,
        std::function<void()> scalarValueCompleted, SurfacePointSelection::TopologyHooks companionTopology) :
        m_repo       (repo)
    ,   m_library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   m_positioner (repo.getMorphPosition())
    ,   m_settings   (repo.get<Settings>("Settings"))
    ,   m_graphics   (repo)
    ,   m_overlay    (repo, [this](const auto& target, const auto* mesh) { return admitted(target, mesh); })
    ,   m_storage    (m_library, m_overlay.cubeIndex())
    ,   m_selection  (repo, history, m_overlay,
            [this] { return m_storage.view(m_storageTarget, m_storageMesh); }, {}, [this] { selected(); },
            [this](Vertex* point) { return m_storage.captureCoordinateTarget(m_storageTarget, m_storageMesh, point); },
            [this](bool) { return prepareLocal(); },
            [this, edited = std::move(edited)](const auto& target, bool prepared, bool canonical, auto route) {
                const auto product = prepared ? m_rawProduct : nullptr;
                if (edited) {
                    edited(target, prepared, canonical, route, product);
                }
            }, topologyHooks(std::move(companionTopology)),
            { CollisionDetector::Key, {}, false, std::move(scalarValueCompleted) })
    ,   m_paint      (std::move(paint))
    ,   m_selectionChanged (std::move(selectionChanged)) {
}

EnvelopeSurfaceAuthoring::~EnvelopeSurfaceAuthoring() {
    *m_alive = false;
    *m_binding = false;
}

SurfacePointSelection::TopologyHooks EnvelopeSurfaceAuthoring::topologyHooks(
        SurfacePointSelection::TopologyHooks companion) {
    const auto alive = m_alive;
    SurfacePointSelection::TopologyHooks hooks;
    hooks.before = [this, alive, before = std::move(companion.before)](const auto& binding, bool interactive) {
        return *alive ? beginTopology(binding, interactive, before) : MeshPointMembership::Preparation {};
    };
    hooks.stored = [this, alive, stored = std::move(companion.stored)](const auto& binding) {
        if (*alive) {
            topologyStored(binding);
            if (stored) {
                stored(binding);
            }
        }
    };
    hooks.detaching = [this, alive, detached = std::move(companion.detaching)](
            const auto& binding, const auto& cubes, const auto& vertices) {
        if (*alive) {
            detaching(binding.target, cubes, vertices);
            if (detached) {
                detached(binding, cubes, vertices);
            }
        }
    };
    hooks.candidate = [this, alive](const auto& binding) -> std::optional<SurfaceTopology::Candidate> {
        return *alive ? constructionSource(binding) : std::nullopt;
    };
    return hooks;
}

std::optional<SurfaceTopology::Candidate> EnvelopeSurfaceAuthoring::constructionSource(
        const MeshPointMembership::Binding& binding) {
    const auto alive = m_alive;
    const auto inputBinding = m_binding;
    const auto construction = m_construction;
    const auto current = [this, alive, inputBinding, binding] {
        return *alive && *inputBinding && m_binding == inputBinding && supportsAuthoringGroup(binding.target.group)
                && sameTarget(binding.target, m_storageTarget) && binding.mesh == m_storageMesh && inputCurrent();
    };
    if (!construction || !current() || !inputReady() || !current()) {
        return std::nullopt;
    }
    const auto snapshot = construction(binding.target, binding.mesh);
    if (!snapshot || !current() || !inputReady() || !current()) {
        return std::nullopt;
    }
    // C1 E3 has no opposite interactor; construction reads its own actual view.
    return SurfaceTopology::Candidate { *snapshot, snapshot->intercepts().size(), false };
}

MeshPointMembership::Preparation EnvelopeSurfaceAuthoring::beginTopology(const MeshPointMembership::Binding& binding,
        bool interactive, const MeshPointMembership::Before& before) {
    const auto alive = m_alive;
    const auto inputBinding = m_binding;
    auto* library = &m_library;
    const auto durable = [library, binding] {
        return binding.mesh != nullptr && library->isLayerTarget(binding.target)
                && library->getMesh(binding.target.group, binding.target.layer) == binding.mesh;
    };
    if (!supportsAuthoringGroup(binding.target.group) || !durable()) {
        return {};
    }
    const bool displayed = sameTarget(binding.target, m_storageTarget) && binding.mesh == m_storageMesh;
    // The companion may retire this owner; keep its callback independently owned.
    const auto callback = before;
    if (callback && !callback(binding, interactive).accepted) {
        return {};
    }
    if (!*alive || !durable()) {
        return {};
    }
    if (!displayed) {
        return { true, false };
    }
    if (m_binding != inputBinding || !*inputBinding || !inputCurrent()
            || !sameTarget(binding.target, m_storageTarget) || binding.mesh != m_storageMesh) {
        return {};
    }
    m_rawProduct.reset();
    m_storage.clear();
    const auto invalidate = m_invalidate;
    if (invalidate) {
        invalidate();
    }
    return { *alive && *inputBinding && durable(), true };
}

void EnvelopeSurfaceAuthoring::topologyStored(const MeshPointMembership::Binding& binding) {
    if (sameTarget(binding.target, m_storageTarget) && binding.mesh == m_storageMesh
            && sameTarget(binding.target, m_overlay.target()) && binding.mesh == m_overlay.mesh()
            && m_library.isLayerTarget(binding.target)
            && m_library.getMesh(binding.target.group, binding.target.layer) == binding.mesh) {
        m_overlay.indexStorage();
        m_vertexIndexVisits += m_storage.rebuildVertices(m_storageMesh);
    }
}

bool EnvelopeSurfaceAuthoring::admitted(const MeshLibrary::LayerTarget& target, const Mesh* mesh) const {
    return mesh != nullptr && target.group == m_graphics.currentGroup()
            && m_library.isCurrentLayerTarget(target) && m_library.getEffectiveMesh(target.group) == mesh
            && m_graphics.authoredMesh() == mesh;
}

MeshSurfaceOverlay::Facts EnvelopeSurfaceAuthoring::facts(int primary) const {
    MeshSurfaceOverlay::Facts result;
    result.target = m_library.currentLayerTarget(m_graphics.currentGroup());
    result.mesh = m_graphics.authoredMesh();
    result.dimensions = EnvelopeSurfacePresentation::dimensions(primary);
    result.ignoresTime = true;
    result.scratchesTime = false;
    result.selectedGroup = LayerGroups::GroupVolume;
    result.phaseLimits = { 0.f, 1.f };
    result.viewableRanges = Mesh2DSelection::captureDepthRanges(result.dimensions, m_positioner);
    result.paths.primaryDimension = primary;
    result.paths.path.xDimension = result.dimensions.x;
    result.paths.path.yDimension = result.dimensions.y;
    result.paths.path.morph = m_positioner.getMorphPosition();
    result.scratch.applicable = false;
    return result;
}

int EnvelopeSurfaceAuthoring::currentGroup() const { return m_graphics.currentGroup(); }

bool EnvelopeSurfaceAuthoring::admitted() const { return admitted(m_overlay.target(), m_overlay.mesh()); }

bool EnvelopeSurfaceAuthoring::inputCurrent() const {
    return *m_binding && m_primary != Vertex::Time && supportsAuthoringGroup(m_storageTarget.group)
            && m_storageMesh == m_overlay.mesh() && sameTarget(m_storageTarget, m_overlay.target())
            && admitted() && m_library.isCurrentEditableMesh(m_storageTarget, m_storageMesh);
}

bool EnvelopeSurfaceAuthoring::inputReady() const {
    if (!inputCurrent() || !m_overlay.admitted() || !m_ready) {
        return false;
    }
    const auto alive = m_alive;
    const auto binding = m_binding;
    const auto ready = m_ready;
    return ready() && *alive && *binding && inputCurrent();
}

bool EnvelopeSurfaceAuthoring::restorationPending() const {
    return inputCurrent() && m_selection.restorationPending();
}

bool EnvelopeSurfaceAuthoring::prepare(int primary) {
    m_primary = primary;
    const auto source = facts(primary);
    if (!m_overlay.prepare(source)) {
        retireInput();
        return false;
    }
    if (primary == Vertex::Time || !supportsAuthoringGroup(source.target.group)
            || !m_library.isCurrentEditableMesh(source.target, source.mesh)) {
        retireInput();
        return true;
    }
    const bool storageChanged = m_storageMesh != source.mesh || !sameTarget(m_storageTarget, source.target);
    if (!*m_binding || storageChanged) {
        const auto alive = m_alive;
        retireInput();
        if (!*alive || *m_binding || m_primary != primary || !admitted(source.target, source.mesh)) {
            return false;
        }
        if (storageChanged) {
            m_storageTarget = source.target;
            m_storageMesh = source.mesh;
            m_vertexIndexVisits += m_storage.rebuildVertices(m_storageMesh);
        }
        m_binding = std::make_shared<bool>(true);
    }
    const auto alive = m_alive;
    const auto binding = m_binding;
    if (inputReady()) {
        m_selection.adopt(scalarSource(), inputPreparation());
    }
    return *alive && *binding;
}

void EnvelopeSurfaceAuthoring::setPreparation(Ready ready, Raw raw, Invalidate invalidate,
                                            Construction construction) {
    const auto previous = std::exchange(m_invalidate, {});
    retireInput();
    m_ready = std::move(ready);
    m_raw = std::move(raw);
    m_construction = std::move(construction);
    m_invalidate = std::move(invalidate);
    if (previous) {
        previous();
    }
}

void EnvelopeSurfaceAuthoring::clearPendingDetail() { m_detail.clearDetail(); }

void EnvelopeSurfaceAuthoring::detail(bool reduced) {
    if (reduced) {
        m_detail.reduce();
    } else {
        m_detail.restore();
    }
}

SurfacePointSelection::Source EnvelopeSurfaceAuthoring::scalarSource() {
    const auto alive = m_alive;
    const auto binding = m_binding;
    const auto valid = [this, alive, binding] { return *alive && *binding && inputCurrent(); };
    SurfacePointSelection::Source source;
    source.spec = VertexPropertySpec::envelope();
    source.limits.fill({ 0.f, 1.f });
    source.active = [] { return true; };
    source.detail = [this, valid](bool reduced) {
        if (valid()) {
            detail(reduced);
        }
    };
    source.prepare = [valid](bool) {
        return valid() ? VertexScalarContext::Preparation { false, true, completionRoute }
                       : VertexScalarContext::Preparation {};
    };
    source.gainValue = [this, valid] {
        return valid() ? prepareGain(false) : VertexScalarContext::Preparation {};
    };
    source.gainEnd = [this, valid] {
        return valid() ? prepareGain(true) : VertexScalarContext::Preparation {};
    };
    // Selection completion/replay and captured guide edits share this producer fact.
    source.guideGraphics = completionRoute;
    return source;
}

SurfacePointSelection::InputPreparation EnvelopeSurfaceAuthoring::inputPreparation() {
    const auto alive = m_alive;
    const auto binding = m_binding;
    const auto valid = [this, alive, binding] { return *alive && *binding && inputCurrent(); };
    return { [this, valid](bool restoring) { return valid() && prepareRaw(restoring) && valid(); },
             [this, valid](bool reduced) {
                 if (valid()) {
                     detail(reduced);
                 }
             }, supportsAuthoringGroup(m_storageTarget.group) };
}

bool EnvelopeSurfaceAuthoring::prepareRaw(bool restoring) {
    const auto alive = m_alive;
    const auto binding = m_binding;
    const auto raw = m_raw;
    m_rawProduct.reset();
    if (!inputCurrent() || !raw) {
        return false;
    }
    auto product = raw(restoring);
    if (!*alive || !*binding || !inputCurrent()) {
        return false;
    }
    m_rawProduct = std::move(product);
    return bool(m_rawProduct);
}

bool EnvelopeSurfaceAuthoring::prepareLocal() {
    return inputCurrent() && m_overlay.prepare(facts(m_primary));
}

VertexScalarContext::Preparation EnvelopeSurfaceAuthoring::prepareGain(bool ending) {
    const auto alive = m_alive;
    const auto binding = m_binding;
    const bool global = ending || m_settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
    if (ending) {
        clearPendingDetail();
    }
    const bool raw = prepareRaw(m_detail.restorationPending());
    const bool prepared = raw && *alive && *binding && prepareLocal();
    return { prepared, global, completionRoute, prepared ? m_rawProduct : nullptr };
}

void EnvelopeSurfaceAuthoring::awaitPrepared() {
    m_rawProduct.reset();
    m_overlay.awaitPrepared();
}

void EnvelopeSurfaceAuthoring::awaitStorageChange() {
    m_overlay.awaitStorageChange();
    m_storage.clear();
    m_storageTarget = {};
    m_storageMesh = nullptr;
    retireInput();
}

Mesh* EnvelopeSurfaceAuthoring::currentDurableMesh(const MeshLibrary::LayerTarget& target) const {
    return EnvelopeMeshChooserSession::canOpen(m_repo, target) ? m_library.getCurrentMesh(target.group) : nullptr;
}

bool EnvelopeSurfaceAuthoring::beforeMeshReplacement(const MeshLibrary::LayerTarget& target, const Mesh& incoming) {
    auto* durable = currentDurableMesh(target);
    return durable != nullptr && (durable == &incoming || beforeMeshRemoval(target, *durable));
}

bool EnvelopeSurfaceAuthoring::beforeMeshRemoval(const MeshLibrary::LayerTarget& target, const Mesh& durable) {
    const auto alive = m_alive;
    if (currentDurableMesh(target) != &durable) {
        return false;
    }
    detaching(target, durable.getCubes(), durable.getVerts());
    return *alive && currentDurableMesh(target) == &durable;
}

bool EnvelopeSurfaceAuthoring::beforeTopology(const MeshLibrary::LayerTarget& target, Mesh* mesh) {
    if (!sameTarget(target, m_overlay.target()) || mesh != m_overlay.mesh()) {
        return true;
    }
    const auto alive = m_alive;
    const auto invalidate = m_invalidate;
    *m_binding = false;
    m_rawProduct.reset();
    m_selection.beforeTopology();
    m_storage.clear();
    m_storageTarget = {};
    m_storageMesh = nullptr;
    m_detail.clear();
    if (invalidate) {
        invalidate();
    }
    return *alive && sameTarget(target, m_overlay.target()) && mesh == m_overlay.mesh();
}

void EnvelopeSurfaceAuthoring::detaching(const MeshLibrary::LayerTarget& target,
        const std::vector<VertCube*>& cubes, const std::vector<Vertex*>& vertices) {
    const int group = m_overlay.selectedGroup();
    if (m_library.isLayerTarget(target) && !vertices.empty()
            && juce::isPositiveAndBelow(group, m_library.getNumGroups())) {
        auto& selected = m_library.getSelectedByType(group);
        if (!selected.empty()) {
            const std::unordered_set<Vertex*> removed(vertices.begin(), vertices.end());
            Mesh2DSelection::retireSelected(selected, removed);
        }
    }
    if (sameTarget(target, m_overlay.target())) {
        m_selection.detaching(cubes, vertices);
    }
}

void EnvelopeSurfaceAuthoring::refreshSelection(bool coordinatesChanged) {
    if (inputCurrent()) {
        m_selection.selectionChanged();
    } else {
        m_overlay.refreshSelection(coordinatesChanged);
    }
}

void EnvelopeSurfaceAuthoring::setMouseOver(bool mouseOver) { m_overlay.setMouseOver(mouseOver); }

bool EnvelopeSurfaceAuthoring::guideAffectsPaths(int channel) const { return m_overlay.guideAffectsPaths(channel); }

void EnvelopeSurfaceAuthoring::observe(VertexScalarContext::Observer observer) { m_selection.observe(std::move(observer)); }

void EnvelopeSurfaceAuthoring::selected() {
    const auto alive = m_alive;
    const auto binding = m_binding;
    const auto paint = m_paint;
    const auto changed = m_selectionChanged;
    if (paint) {
        paint();
    }
    if (*alive && *binding && changed) {
        changed();
    }
}

std::uint64_t EnvelopeSurfaceAuthoring::press(const PointInteractionContext& input,
        const std::function<void(std::uint64_t)>& accepted) {
    return inputReady() ? m_selection.press(input, accepted) : 0;
}

bool EnvelopeSurfaceAuthoring::release(const PointInteractionContext& input, std::uint64_t token) {
    return m_selection.release(input, token);
}

bool EnvelopeSurfaceAuthoring::move(const PointInteractionContext& input, std::uint64_t token) {
    return m_selection.move(input, token);
}

void EnvelopeSurfaceAuthoring::finish(std::uint64_t token) { m_selection.finish(token); }

bool EnvelopeSurfaceAuthoring::finishInput() { return m_selection.finishInput(); }

bool EnvelopeSurfaceAuthoring::ownsInput(std::uint64_t token) const { return inputCurrent() && m_selection.ownsInput(token); }

void EnvelopeSurfaceAuthoring::flushPending() { m_selection.flushPending(); }

bool EnvelopeSurfaceAuthoring::prepareReplay() { return m_selection.prepareReplay(); }

bool EnvelopeSurfaceAuthoring::eraseSelected() { return m_selection.eraseSelected(); }
bool EnvelopeSurfaceAuthoring::connectSelected() { return m_selection.connectSelected(); }
bool EnvelopeSurfaceAuthoring::extrudeSelected() { return m_selection.extrudeSelected(); }

void EnvelopeSurfaceAuthoring::hover(const PointInteractionContext& input) {
    m_selection.previewPointer(input, true);
    if (inputReady()) {
        m_overlay.hover(input);
        m_selection.hover(input);
    }
}

void EnvelopeSurfaceAuthoring::leave() {
    m_selection.leave();
    m_overlay.leave();
}

void EnvelopeSurfaceAuthoring::previewPointer(const PointInteractionContext& context, bool hovering) {
    m_selection.previewPointer(context, hovering);
}

std::optional<AxeOverlayPresentation::Line> EnvelopeSurfaceAuthoring::axePreview() const {
    return m_selection.axePreview();
}

std::optional<float> EnvelopeSurfaceAuthoring::wheelAxe(float deltaY, bool smooth, bool shift, bool command) {
    return m_selection.wheelAxe(deltaY, smooth, shift, command);
}

void EnvelopeSurfaceAuthoring::viewChanged(const PointInteractionContext& input) {
    m_overlay.setView({ input.bounds, input.zoom, input.bounds.width, input.bounds.height });
    m_selection.viewChanged(input);
}

std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> EnvelopeSurfaceAuthoring::captureView(
        const PointInteractionContext& input) {
    return inputReady() ? m_selection.captureView(input) : std::nullopt;
}

bool EnvelopeSurfaceAuthoring::viewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return inputCurrent() && m_selection.viewTargetCurrent(target);
}

bool EnvelopeSurfaceAuthoring::viewPointer(const PointInteractionContext& input, const MeshLibrary::LayerTarget& target) {
    return inputCurrent() && m_selection.viewPointer(input, target);
}

void EnvelopeSurfaceAuthoring::finishView() { m_selection.finishView(); }

void EnvelopeSurfaceAuthoring::retireInput() {
    const auto invalidate = m_invalidate;
    *m_binding = false;
    m_rawProduct.reset();
    m_selection.retire();
    m_detail.clear();
    if (invalidate) {
        invalidate();
    }
}

void EnvelopeSurfaceAuthoring::retire() {
    m_overlay.retire();
    m_storage.clear();
    m_storageTarget = {};
    m_storageMesh = nullptr;
    retireInput();
}

MeshSurfaceOverlay::Product EnvelopeSurfaceAuthoring::product() const { return m_overlay.product(); }

MeshSurfaceOverlay::Counts EnvelopeSurfaceAuthoring::operationCounts() const { return m_overlay.operationCounts(); }

}
