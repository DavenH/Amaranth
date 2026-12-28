#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>
#include <Inter/MeshClickSelection.h>
#include <Inter/MeshInteractionRefresh.h>
#include <Inter/MeshSelectionRelease.h>
#include <Inter/MorphPositioner.h>
#include <Inter/PointListInteraction.h>
#include <Util/CycleEnums.h>

#include "SurfacePointSelection.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

}

struct SurfacePointSelection::Lifetime {
    SurfacePointSelection* owner {};
    std::uint64_t serial {};
};

struct SurfacePointSelection::Continuation {
    explicit Continuation(SurfacePointSelection& owner, bool gap = false) :
            lifetime  (owner.m_lifetime)
        ,   serial    (lifetime->serial)
        ,   token     (owner.m_token)
        ,   capture   (owner.m_nextToken)
        ,   preparedGap (gap || owner.captured())
        ,   operation (owner.m_history.operation()) {
    }

    [[nodiscard]] bool current() const {
        auto* owner = lifetime->owner;
        return operation.valid() && owner != nullptr && lifetime->serial == serial
                && owner->m_token == token && owner->m_nextToken == capture && owner->bound();
    }

    [[nodiscard]] bool valid() const {
        return current() && (preparedGap || lifetime->owner->captured() || lifetime->owner->m_surface.admitted());
    }

    void abandon() const {
        auto* owner = lifetime->owner;
        if (owner != nullptr && lifetime->serial == serial && owner->m_token == token) {
            owner->m_token = 0;
        }
    }

    std::shared_ptr<Lifetime> lifetime;
    std::uint64_t serial;
    std::uint64_t token;
    std::uint64_t capture;
    bool preparedGap;
    SessionHistory::Operation operation;
};

SurfacePointSelection::SurfacePointSelection(SingletonRepo& repo, SessionHistory& history,
        MeshSurfaceOverlay& surface, std::function<MeshPointStorageView()> storage,
        std::function<void()> opposite, std::function<void()> changed,
        std::function<VertexCoordinateEdits::Target(Vertex*)> coordinateTarget,
        std::function<bool(bool)> local,
        std::function<void(const MeshLibrary::LayerTarget&, bool, bool, GraphicRefreshRoute)> edited,
        TopologyHooks topology, InteractionFacts facts) :
        m_library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   m_positioner (repo.getMorphPosition())
    ,   m_settings   (repo.get<Settings>("Settings"))
    ,   m_audio      (repo.get<SynthAudioSource>("SynthAudioSource"))
    ,   m_history    (history)
    ,   m_surface    (surface)
    ,   m_interaction (std::move(facts))
    ,   m_edits      (history)
    ,   m_effects    (history, m_settings)
    ,   m_frames     (m_library, history, m_edits)
    ,   m_drag       (history, m_settings, m_edits, m_effects)
    ,   m_topology   (repo, history, m_effects, surface, { [this, before = std::move(topology.before)](const auto& binding, bool interactive) {
            if (!interactive && binding.mesh == m_mesh && sameTarget(binding.target, m_target)) {
                beforeTopology();
            }
            return before ? before(binding, interactive) : MeshPointMembership::Preparation { true, true };
        }, std::move(topology.stored), std::move(topology.detaching), std::move(topology.candidate) })
    ,   m_storage    (std::move(storage))
    ,   m_opposite   (std::move(opposite))
    ,   m_changed    (std::move(changed))
    ,   m_coordinateTarget (std::move(coordinateTarget))
    ,   m_local      (std::move(local))
    ,   m_edited     (std::move(edited))
    ,   m_lifetime   (std::make_shared<Lifetime>()) {
    m_lifetime->owner = this;
    const std::weak_ptr<Lifetime> weak = m_lifetime;
    m_scalar.setEraseCommand({ [weak] {
        const auto held = weak.lock();
        return held && held->owner != nullptr && held->owner->canEraseSelected();
    }, [weak] {
        const auto held = weak.lock();
        return held && held->owner != nullptr && held->owner->eraseSelected();
    } });
    m_scalar.setSelectedCommand(SelectedCommandKind::Extrude, { [weak] {
        const auto held = weak.lock();
        return held && held->owner != nullptr && held->owner->canExtrudeSelected();
    }, [weak] {
        const auto held = weak.lock();
        return held && held->owner != nullptr && held->owner->extrudeSelected();
    } });
    surface.setSelectedFrames([this]() -> const std::vector<VertexFrame>& {
        static const std::vector<VertexFrame> empty;
        return bound() && m_mesh == m_surface.mesh() && sameTarget(m_target, m_surface.target())
                && m_selectedGroup == m_surface.selectedGroup() ? m_frames.selected() : empty;
    });
}

SurfacePointSelection::~SurfacePointSelection() {
    m_lifetime->owner = nullptr;
    m_surface.setSelectedFrames({});
    m_frames.retire(m_target);
}

bool SurfacePointSelection::bound() const {
    return m_library.isCurrentEditableMesh(m_target, m_mesh);
}

MeshSelectionGeometry::Links SurfacePointSelection::links() const {
    return { m_settings.getGlobalSettingValue(AppSettings::LinkYellow) == 1,
             m_settings.getGlobalSettingValue(AppSettings::LinkRed) == 1,
             m_settings.getGlobalSettingValue(AppSettings::LinkBlue) == 1 };
}

void SurfacePointSelection::adopt(Source source, InputPreparation preparation) {
    if (!m_surface.admitted()) {
        return;
    }
    const bool rebound = m_mesh != m_surface.mesh() || !sameTarget(m_target, m_surface.target())
            || m_selectedGroup != m_surface.selectedGroup();
    if (rebound) {
        retire();
        m_target = m_surface.target();
        m_selectedGroup = m_surface.selectedGroup();
        m_mesh = const_cast<Mesh*>(m_surface.mesh());
        m_collision = std::make_shared<CollisionDetector>(nullptr, m_interaction.collisionDimension);
    }
    m_source = std::move(source);
    m_inputPreparation = std::move(preparation);
    membershipPublished();
    m_frames.setSurface(m_target.group, m_surface.dimensions(), m_surface.wrapsVertices(),
            m_source.spec.isEnvelope, m_selectedGroup);
    if (rebound && m_view) {
        m_frames.retagView(*m_view);
    }
    if (!captured()) {
        captureContext();
    }
}

void SurfacePointSelection::membershipPublished() {
    if (bound() && m_surface.admitted() && m_mesh == m_surface.mesh()
            && sameTarget(m_target, m_surface.target())) {
        m_topology.published();
    }
}

bool SurfacePointSelection::membershipPending() const { return bound() && m_topology.pending(); }

void SurfacePointSelection::observe(VertexScalarContext::Observer observer) { m_scalar.observe(std::move(observer)); }

void SurfacePointSelection::prepareSelected() {
    m_frames.prepareSelected(m_positioner.getMorphPosition(), links());
    m_surface.refreshSelection(true);
}

bool SurfacePointSelection::prepareFrames() {
    const auto& current = m_surface.selectionCurrent();
    m_frames.prepare(current.vertex, current.cube, m_surface.selectionMorph(),
            m_positioner.getMorphPosition(), links());
    m_surface.refreshSelection(true);
    return captureContext();
}

void SurfacePointSelection::refreshBounds() {
    if (m_input) {
        m_frames.refreshBounds(*m_input, pointWorldPosition(*m_input, { 0.f, 1.f }));
    }
}

bool SurfacePointSelection::captureContext() {
    if (!bound()) {
        return false;
    }
    const auto storage = m_storage();
    if (storage.mesh != m_mesh || !sameTarget(storage.target, m_target) || !storage.vertexIndex) {
        return false;
    }
    const std::weak_ptr<Lifetime> weak = m_lifetime;
    const auto serial = m_lifetime->serial;
    auto feedback = m_scalar.acceptedFeedback(m_target, [weak, serial] {
        const auto held = weak.lock();
        if (held && held->owner != nullptr && held->serial == serial && held->owner->bound()) {
            held->owner->acceptedValue();
        }
    });
    const auto captured = VertexScalarContext::capture(m_target, m_mesh,
            m_library.getSelectedByType(m_selectedGroup), m_frames.selected(), storage.vertexIndex,
            m_source.spec, m_source.limits, m_surface.wrapsVertices(), true,
            m_source.detail, m_source.prepare, std::move(feedback), storage.cubeIndex,
            m_source.gainValue, m_source.gainEnd, m_collision,
            m_interaction.scalarValueCompleted, m_source.guideGraphics);
    if (!captured) {
        return false;
    }
    m_scalar.prepare(captured);
    return true;
}

bool SurfacePointSelection::notify(bool focus, const Continuation& continuation) {
    if (focus) {
        ++m_counts.focusNotifications;
    } else {
        ++m_counts.selectionNotifications;
    }
    m_scalar.notify(focus);
    return continuation.valid();
}

std::optional<PointListInteraction::SelectorAction> SurfacePointSelection::preparePress(
        const PointInteractionContext& input, const Vertex2& world,
        const Continuation& continuation, const std::function<void(std::uint64_t)>& accepted) {
    if (accepted) {
        accepted(continuation.token);
        if (!continuation.valid()) {
            return std::nullopt;
        }
    }
    m_surface.setPointer(input, world);
    if (!prepareFrames() || !continuation.valid() || !notify(false, continuation)) {
        return std::nullopt;
    }
    return selectionAction(input, world);
}

PointListInteraction::SelectorAction SurfacePointSelection::selectionAction(
        const PointInteractionContext& input, const Vertex2& world) const {
    const auto& pointer = input.pointer;
    return PointListInteraction::selectorAction({
        pointer.leftButtonDown, pointer.rightButtonDown, pointer.middleButtonDown,
        { pointer.modifiers.isCommandDown(), pointer.modifiers.isShiftDown(), pointer.modifiers.isAltDown() },
        m_settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1, false, m_highlightEdge >= 0,
        false, false, m_frames.contains(input, world) });
}

bool SurfacePointSelection::focusAndLocate(const PointInteractionContext& input, const Continuation& continuation) {
    if (!notify(true, continuation)) {
        return false;
    }
    m_surface.hover(input);
    return continuation.valid();
}

bool SurfacePointSelection::select(const PointInteractionContext& input, const Vertex2& world,
                                   const Continuation& continuation) {
    MeshClickSelection::Hooks hooks;
    hooks.fallback = [this, world] {
        ++m_counts.fallbackSearches;
        return MeshSelectionGeometry::closestVertex(m_mesh->getVerts(), m_surface.dimensions(),
                m_surface.selectionMorph(), world).vertex;
    };
    hooks.repaint = [this] { m_surface.refreshSelection(true); };
    hooks.refreshBounds = [this] { refreshBounds(); };
    hooks.prepareSelectedFrames = [this] { prepareSelected(); };
    hooks.prepareFramesAndNotify = [this, &continuation] {
        return prepareFrames() && continuation.valid() && notify(false, continuation);
    };
    hooks.updateOpposite = m_opposite;
    const auto selected = MeshClickSelection::apply({ m_library.getSelectedByType(m_selectedGroup),
            m_surface.selectionCurrent().vertex, true }, input.pointer.modifiers.isShiftDown(), hooks);
    return selected.has_value() && continuation.valid();
}

bool SurfacePointSelection::dispatchPress(const PointInteractionContext& input, const Vertex2& world,
        const Continuation& continuation, const std::function<void(std::uint64_t)>& accepted) {
    const auto action = preparePress(input, world, continuation, accepted);
    if (action && m_settings.getGlobalSettingValue(AppSettings::Tool) == Tools::Axe) {
        m_refreshOnClickRelease = false;
        return (m_interaction.topologyAvailable || m_inputPreparation.membershipAvailable)
                && captureAxe(world, continuation);
    }
    using Action = PointListInteraction::SelectorAction;
    if (action && *action == Action::Create) {
        m_refreshOnClickRelease = false;
        return (m_interaction.topologyAvailable || m_inputPreparation.membershipAvailable)
                && captureCreation(world, continuation);
    }
    if (!action || (*action != Action::Select && *action != Action::BoxSelect
            && *action != Action::DragCorner && *action != Action::ClearSelection && *action != Action::SelectConnected)) {
        return false;
    }
    m_refreshOnClickRelease = *action == Action::Select;
    if ((*action == Action::ClearSelection && !clearSelection(continuation))
            || (*action == Action::SelectConnected && !selectConnected(continuation))) {
        return false;
    }
    if ((*action == Action::Select && !select(input, world, continuation)) || !focusAndLocate(input, continuation)) {
        return false;
    }
    return (*action == Action::BoxSelect || *action == Action::DragCorner)
            ? captureGroup(*action == Action::BoxSelect, continuation) : captureDrag(continuation);
}

bool SurfacePointSelection::captureAxe(const Vertex2& world, const Continuation& continuation) {
    const MeshPointMembership::Binding binding { m_target, m_mesh, m_selectedGroup, true };
    const auto edited = m_edited;
    const auto route = m_source.guideGraphics;
    // Axe retains C1's distinct offset-position current and target values.
    const auto outcome = m_topology.axe(binding, m_surface.dimensions(), m_positioner.getOffsetPosition(true),
            MeshSurfaceCut::verticalSegment(world, m_axeRadius), m_collision,
            [&continuation] { return continuation.valid(); });
    if (!outcome || !continuation.valid() || !captureAxeInput(outcome->selected, continuation)) {
        // Membership admission may retire the source even when the quiet write
        // rejects. Restore only this retained input or an accepted old target.
        if ((outcome || continuation.current()) && continuation.operation.valid()
                && continuation.lifetime->owner != nullptr && edited) {
            edited(binding.target, false, true, route);
        }
        return false;
    }
    m_surface.awaitStorageChange();
    if (!completeTopology(binding, true, outcome->removal, false, {}, true) || !continuation.current()) {
        return false;
    }
    m_surface.locateRetained();
    const auto current = m_surface.selectionCurrent();
    m_drag.setCurrent(current.vertex, current.cube);
    const auto active = m_source.active;
    const bool globalUpdate = active && active();
    if (!continuation.current()) {
        return false;
    }
    if (MeshInteractionRefresh::remainingChangeAfterRefresh(true, false, globalUpdate)) {
        m_effects.retainChange();
    }
    return true;
}

bool SurfacePointSelection::captureAxeInput(const std::vector<Vertex*>& selected,
                                          const Continuation& continuation) {
    m_library.getSelectedByType(m_selectedGroup) = selected;
    // C1 retains the pre-cut moving frames through this ordinary Selection
    // drag. Only its selected frames change before the trailing locate.
    m_frames.prepareSelection(m_positioner.getMorphPosition(), links());
    m_surface.refreshSelection(true);
    return captureContext() && continuation.valid() && notify(false, continuation)
            && notify(true, continuation) && captureDrag(continuation);
}

bool SurfacePointSelection::captureCreation(const Vertex2& world, const Continuation& continuation) {
    const MeshPointMembership::Binding binding { m_target, m_mesh, m_selectedGroup, true };
    const auto edited = m_edited;
    const auto route = m_source.guideGraphics;
    const auto candidate = m_topology.candidate(binding);
    if (!candidate || !continuation.valid() || !m_input) {
        return false;
    }
    const auto& input = *m_input;
    const MeshPointMembership::Context context {
        { world.y, 0.5f, 0.f, candidate->outerInterceptCount, candidate->is3D },
        m_surface.dimensions(), candidate->prepared, world, m_surface.selectionMorph(),
        { input.bounds, input.zoom, input.bounds.width, input.bounds.height }, m_collision
    };
    const auto created = m_topology.create(binding, context, [&continuation] { return continuation.valid(); });
    if (!continuation.valid() || !captureCreationInput(created, continuation)) {
        if (created && continuation.operation.valid() && continuation.lifetime->owner != nullptr && edited) {
            edited(binding.target, false, true, route);
        }
        return false;
    }
    if (!created) {
        return true;
    }
    // Preserve the original pair slots until both membership roles have run.
    // Capture already admits this input through the owning preparation gap.
    m_surface.awaitStorageChange();
    if (!completeTopology(binding, true, false, false) || !continuation.current()) {
        return false;
    }
    const auto current = m_surface.selectionCurrent();
    m_drag.setCurrent(current.vertex, current.cube);
    m_effects.retainChange();
    return true;
}

bool SurfacePointSelection::captureCreationInput(const std::optional<MeshPointMembership::Created>& created,
                                                const Continuation& continuation) {
    auto& current = m_surface.selectionCurrent();
    current.vertex = created ? created->vertex : nullptr;
    current.cube = created ? created->cube : nullptr;
    m_frames.clearSelection();
    prepareSelected();
    if (!captureContext() || !continuation.valid() || !notify(true, continuation)) {
        return false;
    }
    const auto origin = created ? MeshPointDrag::Origin::Created : MeshPointDrag::Origin::RejectedCreation;
    if (!captureDrag(continuation, origin) || !continuation.valid()) {
        return false;
    }
    m_surface.locateRetained();
    m_drag.setCurrent(current.vertex, current.cube);
    return true;
}

bool SurfacePointSelection::clearSelection(const Continuation& continuation) {
    m_frames.clearSelection();
    m_highlightEdge = -1;
    m_surface.refreshSelection(true);
    return captureContext() && continuation.valid();
}

bool SurfacePointSelection::selectConnected(const Continuation& continuation) {
    {
        const juce::ScopedLock gate(m_audio.getLock());
        MeshConnectedSelection::selectPrimary(m_library.getSelectedByType(m_selectedGroup),
                m_surface.selectionCurrent().vertex, m_surface.dimensions().x, &m_counts.connected);
    }
    return prepareFrames() && continuation.valid() && notify(false, continuation);
}

bool SurfacePointSelection::acceptsPress(const PointInteractionContext& input) const {
    return m_surface.admitted() && bound() && m_token == 0
            && (m_settings.getGlobalSettingValue(AppSettings::Tool) == Tools::Selector
                || m_settings.getGlobalSettingValue(AppSettings::Tool) == Tools::Axe)
            && input.bounds.width > 0 && input.bounds.height > 0 && ViewportGeometry::isValidZoom(input.zoom);
}

std::uint64_t SurfacePointSelection::press(const PointInteractionContext& input,
                                         const std::function<void(std::uint64_t)>& accepted) {
    previewPointer(input);
    if (!acceptsPress(input)) {
        return 0;
    }
    m_viewContext.reset();
    m_input = input;
    m_token = ++m_nextToken;
    const Continuation continuation(*this);
    const auto world = pointWorldPosition(input, { 0.f, 1.f });
    if (!dispatchPress(input, world, continuation, accepted) || !publishSelection(continuation)) {
        continuation.abandon();
        return 0;
    }
    return continuation.token;
}

bool SurfacePointSelection::release(const PointInteractionContext& input, std::uint64_t token) {
    if (!ownsInput(token)) {
        return false;
    }
    const Continuation continuation(*this);
    m_input = input;
    if (m_frames.active()) {
        const bool completed = finishGroup(continuation, true);
        if (!completed || !continuation.valid()) {
            return false;
        }
        m_token = 0;
        return true;
    }
    if (m_drag.moved() || m_drag.creationOrigin()) {
        const bool completed = m_drag.finish([this, &continuation] {
            return physicalRelease(continuation);
        });
        if (!completed || !continuation.valid()) {
            return false;
        }
        m_token = 0;
        return true;
    }
    if (!m_drag.finish() || !continuation.valid()) {
        return false;
    }
    if (m_refreshOnClickRelease && !m_library.getSelectedByType(m_selectedGroup).empty()) {
        prepareSelected();
        if (!captureContext() || !continuation.valid() || !notify(true, continuation)) {
            continuation.abandon();
            return false;
        }
        refreshBounds();
    }
    if (!physicalRelease(continuation) || !publishSelection(continuation)) {
        return false;
    }
    m_token = 0;
    return true;
}

MeshPointDrag::Context SurfacePointSelection::dragContext(const PointInteractionContext& input) {
    const auto& pointer = input.pointer;
    MeshPointDrag::Context context {
        pointWorldPosition(input, { 0.f, 1.f }), { input.minorX, input.minorY },
        { pointer.modifiers.isCommandDown(), pointer.modifiers.isShiftDown(), pointer.modifiers.isAltDown() },
        pointer.leftButtonDown, pointer.rightButtonDown, m_library.getSelectedByType(m_selectedGroup),
        m_surface.selectionMorph(), m_positioner.getMorphPosition(), links(),
        [](Vertex*) { return juce::Range<float>(0.f, 1.f); }, m_surface.wrapsVertices(), {}
    };
    context.yLimits = m_surface.phaseLimits();
    context.is3D = true;
    context.selectorEligible = m_settings.getGlobalSettingValue(AppSettings::Tool) == Tools::Selector;
    context.dimensionCheck = m_surface.dimensions().numHidden() > 0;
    context.snapModifiers = PointListInteraction::Modifiers {
        input.snapModifiers.isCommandDown(), input.snapModifiers.isShiftDown(), input.snapModifiers.isAltDown()
    };
    return context;
}

SurfaceEditEffects::Source SurfacePointSelection::editSource() const {
    const std::weak_ptr<Lifetime> weak = m_lifetime;
    const auto serial = m_lifetime->serial;
    const auto valid = [weak, serial] {
        const auto held = weak.lock();
        return held && held->owner != nullptr && held->serial == serial && held->owner->bound();
    };
    SurfaceEditEffects::Source source;
    source.target = m_target;
    source.current = valid;
    source.active = m_source.active;
    const auto raw = m_inputPreparation.raw;
    source.raw = [valid, weak, raw] {
        const auto held = weak.lock();
        if (!held || held->owner == nullptr || !valid() || !raw) {
            return false;
        }
        const bool restoring = held->owner->m_effects.restorationPending();
        return raw(restoring) && valid();
    };
    const auto local = m_local;
    source.local = [valid, local] { return valid() && local && local(false) && valid(); };
    source.opposite = [valid, local] { return valid() && local && local(true) && valid(); };
    source.detail = m_inputPreparation.detail;
    const auto edited = m_edited;
    const auto target = m_target;
    const auto route = m_source.guideGraphics;
    source.publish = [valid, edited, target, route](bool prepared, bool canonical) {
        if (valid() && edited) {
            edited(target, prepared, canonical, route);
        }
    };
    return source;
}

bool SurfacePointSelection::captureDrag(const Continuation& continuation, MeshPointDrag::Origin origin) {
    if (!m_input) {
        return false;
    }
    const auto& current = m_surface.selectionCurrent();
    return m_drag.capture({ m_target, m_mesh, m_coordinateTarget, m_collision },
            current.vertex, current.cube, m_surface.dimensions(), m_frames.moving(),
            dragContext(*m_input), editSource(), [&continuation] { return continuation.current(); }, origin,
            m_source.spec.isEnvelope);
}

bool SurfacePointSelection::captured() const { return m_drag.captured() || m_frames.active(); }

bool SurfacePointSelection::publishSelection(const Continuation& continuation) {
    if (!continuation.valid()) {
        return false;
    }
    const auto callback = m_changed;
    if (callback) {
        callback();
    }
    return continuation.valid();
}

bool SurfacePointSelection::physicalRelease(const Continuation& continuation) {
    ++m_counts.physicalReleases;
    const auto extraMouseUp = m_interaction.extraMouseUp;
    if (extraMouseUp) {
        extraMouseUp();
    }
    return continuation.valid();
}

bool SurfacePointSelection::captureGroup(bool marquee, const Continuation& continuation) {
    if (!m_input || !m_effects.capture(editSource()) || !continuation.current()) {
        return false;
    }
    SurfaceSelectionFrames::GroupBinding binding;
    binding.target = m_target;
    binding.mesh = m_mesh;
    binding.hits = [this](const SelectionGesture::Context& context, juce::Rectangle<int> box) {
        return m_surface.interceptsInBox(context.viewport, box);
    };
    binding.captureTarget = m_coordinateTarget;
    binding.collision = m_collision;
    binding.yLimits = m_surface.phaseLimits();
    binding.checkCollisions = [this] {
        return m_settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1;
    };
    const auto world = pointWorldPosition(*m_input, { 0.f, 1.f });
    return marquee
            ? m_frames.beginMarquee(std::move(binding), *m_input, world)
            : m_frames.beginHandle(std::move(binding), *m_input, world, m_highlightEdge);
}

bool SurfacePointSelection::moveGroup(const PointInteractionContext& input, const Continuation& continuation) {
    const auto event = m_effects.beginEvent();
    if (!event.valid()) {
        return false;
    }
    const auto world = pointWorldPosition(input, { 0.f, 1.f });
    m_surface.setPointer(input, world);
    SelectionGesture::Movement movement;
    {
        const juce::ScopedLock gate(m_audio.getLock());
        movement = m_frames.update(input, world);
    }
    if (!movement.valid || !continuation.valid() || !event.valid()) {
        return false;
    }
    m_frames.copyLogicalCoordinates();
    m_surface.refreshSelection(true);
    if (!m_effects.refreshMovement({ true, movement.prepareLocal, movement.firstMove,
                                    movement.loweredDetail }, event)) {
        return false;
    }
    return publishSelection(continuation);
}

bool SurfacePointSelection::finishGroup(const Continuation& continuation, bool physical) {
    const auto event = m_effects.beginEvent();
    if (physical && (!event.valid() || !m_frames.seal())) {
        return false;
    }
    if (physical && !MeshSelectionRelease::prepare(!m_library.getSelectedByType(m_selectedGroup).empty(), {
        [this, &continuation, &event] {
            prepareSelected();
            return captureContext() && continuation.valid() && event.valid();
        }, [this, &continuation, &event] {
            return notify(true, continuation) && event.valid();
        }, [this, &continuation, &event] {
            refreshBounds();
            return continuation.valid() && event.valid();
        }
    })) {
        return false;
    }
    const auto completion = m_frames.finish(false, false);
    if (!completion || !continuation.valid() || !event.valid()) {
        return false;
    }
    const auto physicalUp = physical ? std::function<bool()>([this, &continuation] {
        return physicalRelease(continuation);
    }) : std::function<bool()> {};
    if (!m_effects.finish({ completion->accepted, completion->moved, completion->recorded }, event, physicalUp)) {
        return false;
    }
    return publishSelection(continuation);
}

bool SurfacePointSelection::move(const PointInteractionContext& input, std::uint64_t token) {
    previewPointer(input);
    if (!ownsInput(token)) {
        return false;
    }
    const Continuation continuation(*this);
    m_input = input;
    if (m_frames.active()) {
        return moveGroup(input, continuation);
    }
    m_surface.setPointer(input, pointWorldPosition(input, { 0.f, 1.f }));
    MeshPointDrag::Movement movement;
    {
        const juce::ScopedLock gate(m_audio.getLock());
        const auto context = dragContext(input);
        if (context.selectorEligible && !m_drag.creationOrigin()
                && !PointListInteraction::selectionButton(context.left, context.right,
                        m_settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1)) {
            return true;
        }
        movement = m_drag.move(context, [this, &continuation] {
            m_frames.prepareSelection(m_positioner.getMorphPosition(), links());
            return captureContext() && continuation.valid() && notify(false, continuation);
        });
    }
    if (!movement.valid || !continuation.valid()) {
        return false;
    }
    m_frames.copyLogicalCoordinates();
    m_surface.refreshSelection(true);
    if (!notify(false, continuation)) {
        return false;
    }
    return m_drag.refreshMovement(movement) && continuation.valid();
}

bool SurfacePointSelection::finishInput() {
    if (m_token == 0 && !captured()) {
        m_effects.flushPending();
        return true;
    }
    const Continuation continuation(*this);
    const bool completed = m_frames.active() ? finishGroup(continuation, false) : m_drag.finish();
    if (!continuation.valid()) {
        return false;
    }
    m_token = 0;
    m_effects.flushPending();
    return completed;
}

void SurfacePointSelection::flushPending() { m_effects.flushPending(); }

bool SurfacePointSelection::restorationPending() const {
    return bound() && m_effects.restorationPending();
}

bool SurfacePointSelection::canEraseSelected() const {
    return topologyAvailable() && !m_library.getSelectedByType(m_selectedGroup).empty();
}

bool SurfacePointSelection::canExtrudeSelected() const { return topologyAvailable(); }

bool SurfacePointSelection::topologyAvailable() const {
    return (m_interaction.topologyAvailable || m_inputPreparation.membershipAvailable)
            && bound() && m_collision && (m_surface.admitted() || captured());
}

std::optional<SurfaceEditEffects::Completion> SurfacePointSelection::finishTopologyInput() {
    const Continuation continuation(*this);
    std::optional<SurfaceEditEffects::Completion> completion;
    if (m_frames.active()) {
        const auto group = m_frames.finish(false, false);
        if (group) {
            completion = m_effects.captureCompletion({ group->accepted, group->moved, group->recorded });
        }
    } else if (m_drag.captured()) {
        completion = m_drag.finishCoordinates();
    } else {
        completion = m_effects.captureCompletion({ true, m_effects.pending(), false });
    }
    if (!continuation.valid() || !completion || !completion->accepted) {
        return {};
    }
    m_token = 0;
    return completion;
}

bool SurfacePointSelection::eraseSelected() {
    return changeSelectedTopology(TopologyCommand::Erase);
}

bool SurfacePointSelection::connectSelected() {
    return changeSelectedTopology(TopologyCommand::Connect);
}

bool SurfacePointSelection::extrudeSelected() {
    return changeSelectedTopology(TopologyCommand::Extrude);
}

MeshSurfaceConnection::Context SurfacePointSelection::connectionContext() const {
    return { m_surface.dimensions(), m_settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis),
             m_positioner.getOffsetPosition(true), m_positioner.getMorphPosition(),
             m_settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1 };
}

bool SurfacePointSelection::changeSelectedTopology(TopologyCommand command) {
    const auto lifetime = m_lifetime;
    const auto serial = lifetime->serial;
    const auto capture = m_nextToken;
    const MeshPointMembership::Binding binding { m_target, m_mesh, m_selectedGroup, true };
    const auto edited = m_edited;
    const auto route = m_source.guideGraphics;
    const auto operation = m_history.operation();
    const auto sameBinding = [lifetime, serial, capture, binding, &operation] {
        const auto* owner = lifetime->owner;
        return operation.valid() && owner != nullptr && lifetime->serial == serial && owner->bound()
                && owner->m_nextToken == capture
                && owner->m_mesh == binding.mesh && sameTarget(owner->m_target, binding.target);
    };
    const bool connecting = command == TopologyCommand::Connect;
    const bool extruding = command == TopologyCommand::Extrude;
    const bool erasing = command == TopologyCommand::Erase;
    if (!sameBinding() || (erasing ? !canEraseSelected() : !topologyAvailable())) {
        return false;
    }
    const auto commandView = m_input ? m_input : m_view;
    std::optional<SurfaceExtrusion::Context> extrusion;
    if (extruding) {
        if (!commandView || !SurfaceExtrusion::acceptsSelection(m_library.getSelectedByType(m_selectedGroup).size())) {
            return false;
        }
        extrusion = SurfaceExtrusion::Context {
            connectionContext(), m_surface.pointer(), m_surface.selectionMorph(),
            { commandView->bounds, commandView->zoom, commandView->bounds.width, commandView->bounds.height }
        };
    }
    if (connecting && !MeshSurfaceConnection::acceptsSelection(m_library.getSelectedByType(m_selectedGroup).size())) {
        const Continuation continuation(*this);
        m_library.getSelectedByType(m_selectedGroup).clear();
        if (prepareFrames() && continuation.valid()) {
            if (finishConnectionSelection(continuation, false, false) && m_local) {
                m_local(true);
            }
        }
        return false;
    }
    const auto input = finishTopologyInput();
    if (!input || !sameBinding()
            || m_token != 0 || captured() || m_history.active()) {
        return false;
    }
    beforeTopology();
    const Continuation continuation(*this, true);
    if (!continuation.current()) {
        return false;
    }
    auto view = topologyView(binding, continuation);
    view.alive = [lifetime, &operation] { return operation.valid() && lifetime->owner != nullptr; };
    view.unprepared = [edited, route](const auto& target) {
        if (edited) {
            edited(target, false, true, route);
        }
    };
    SurfaceTopology::CommandResult result;
    if (connecting) {
        result = m_topology.connect(binding, connectionContext(), m_collision, *input, std::move(view));
    } else if (extruding) {
        result = m_topology.extrude(binding, *extrusion, m_collision, *input, std::move(view));
    } else {
        result = m_topology.erase(binding, m_collision, *input, std::move(view));
    }
    if (result.restoreSelection && continuation.current() && m_local && m_local(false) && continuation.current()) {
        captureContext();
    }
    if (connecting && continuation.current()
            && !finishConnectionSelection(continuation, true, result.complete)) {
        return false;
    }
    if (extruding && continuation.current()
            && !finishExtrusionSelection(continuation, std::move(result.selected), result.accepted)) {
        return false;
    }
    if (erasing && result.complete && continuation.current()) {
        // C1 Erase recomputes empty-selection pivots before its queued roles.
        m_frames.prepareSelection(m_positioner.getMorphPosition(), links());
    }
    const bool accepted = result.complete
            ? completeTopology(binding, true, erasing, erasing, input, extruding) : result.accepted;
    if (connecting && continuation.current() && m_local) {
        m_local(true);
    }
    return accepted;
}

bool SurfacePointSelection::finishExtrusionSelection(const Continuation& continuation,
        std::vector<Vertex*> selected, bool accepted) {
    if (!clearTopologySelection(continuation, false, !accepted)) {
        return false;
    }
    m_library.getSelectedByType(m_selectedGroup) = std::move(selected);
    m_frames.prepareSelection(m_positioner.getMorphPosition(), links());
    refreshBounds();
    m_surface.refreshSelection(true);
    return captureContext() && continuation.current() && notify(false, continuation);
}

bool SurfacePointSelection::finishConnectionSelection(const Continuation& continuation,
                                                      bool clearCurrent, bool resetBox) {
    if (!continuation.current() || (clearCurrent && !clearTopologySelection(continuation, resetBox))) {
        return false;
    }
    m_frames.prepareSelection(m_positioner.getMorphPosition(), links());
    m_surface.refreshSelection(true);
    if (!captureContext() || !continuation.current() || !notify(false, continuation)) {
        return false;
    }
    return continuation.current();
}

bool SurfacePointSelection::clearTopologySelection(const Continuation& continuation,
                                                  bool resetBox, bool notifySelection) {
    if (!continuation.current()) {
        return false;
    }
    m_library.getSelectedByType(m_selectedGroup).clear();
    m_frames.clear(resetBox);
    // C1 clears these frames without recalculating the last selection pivots.
    m_frames.copyLogicalCoordinates();
    auto& current = m_surface.selectionCurrent();
    current.vertex = nullptr;
    current.cube = nullptr;
    if (resetBox) {
        m_highlightEdge = -1;
    }
    m_surface.refreshSelection(true);
    return !notifySelection || (captureContext() && continuation.current() && notify(false, continuation));
}

SurfaceTopology::View SurfacePointSelection::topologyView(
        const MeshPointMembership::Binding& binding, const Continuation& continuation) {
    SurfaceTopology::View result;
    result.alive = [&continuation] {
        return continuation.operation.valid() && continuation.lifetime->owner != nullptr;
    };
    result.current = [&continuation, binding] {
        const auto* owner = continuation.lifetime->owner;
        return continuation.current() && owner->m_mesh == binding.mesh && sameTarget(owner->m_target, binding.target);
    };
    result.clearSelection = [&continuation] {
        return continuation.current() && continuation.lifetime->owner->clearTopologySelection(continuation);
    };
    result.source = [&continuation] {
        const auto* owner = continuation.lifetime->owner;
        return continuation.operation.valid() && owner != nullptr ? owner->editSource() : SurfaceEditEffects::Source {};
    };
    return result;
}

bool SurfacePointSelection::completeTopology(const MeshPointMembership::Binding& binding, bool forward, bool removal, bool initial,
                                            const std::optional<SurfaceEditEffects::Completion>& input,
                                            bool preserveInitialSelection) {
    const auto edited = m_edited;
    const auto route = m_source.guideGraphics;
    const auto raw = m_inputPreparation.raw;
    const Continuation continuation(*this, true);
    auto view = topologyView(binding, continuation);
    if (!view.alive()) {
        return false;
    }
    view.raw = [raw] { return raw && raw(false); };
    view.unprepared = [edited, route](const auto& target) {
        if (edited) {
            edited(target, false, true, route);
        }
    };
    return continuation.lifetime->owner->m_topology.complete(
            binding, forward, removal, initial, std::move(view), input, preserveInitialSelection);
}

bool SurfacePointSelection::prepareReplay() {
    if (const auto replayed = m_topology.takeReplayedTarget()) {
        return completeTopology(replayed->binding, replayed->forward, replayed->removal, false);
    }
    const auto edited = m_edited;
    const auto route = m_source.guideGraphics;
    if (captured()) {
        return false;
    }
    return m_effects.prepareReplay(m_edits.takeReplayedTarget(), editSource(), [edited, route](const auto& target) {
        if (edited) {
            edited(target, false, true, route);
        }
    });
}

void SurfacePointSelection::finish(std::uint64_t token) {
    if (token != 0 && token == m_token) {
        finishInput();
    }
}

bool SurfacePointSelection::ownsInput(std::uint64_t token) const {
    const auto source = m_scalar.context();
    return token != 0 && token == m_token && bound() && source && source->admitted(m_library);
}

MeshSurfaceSelection::Current SurfacePointSelection::current() const {
    const auto source = m_scalar.context();
    return bound() && source && source->admitted(m_library)
            ? m_surface.selectionCurrent() : MeshSurfaceSelection::Current {};
}

void SurfacePointSelection::selectionChanged() {
    if (bound()) {
        m_frames.copyLogicalCoordinates();
        m_surface.refreshSelection(true);
    }
}

void SurfacePointSelection::acceptedValue() {
    m_frames.copyLogicalCoordinates();
    refreshBounds();
    m_surface.refreshSelection(true);
}

std::optional<std::pair<MeshLibrary::LayerTarget, Vertex2>> SurfacePointSelection::captureView(
        const PointInteractionContext& input) {
    if (!acceptsPress(input) || captured()) {
        return std::nullopt;
    }
    const auto world = pointWorldPosition(input, { 0.f, 1.f });
    if (selectionAction(input, world) != PointListInteraction::SelectorAction::MiddleZoom) {
        return std::nullopt;
    }
    m_viewContext.reset();
    ++m_nextToken;
    m_input = input;
    const Continuation continuation(*this);
    const auto action = preparePress(input, world, continuation, {});
    if (!action || *action != PointListInteraction::SelectorAction::MiddleZoom || !continuation.valid()) {
        return std::nullopt;
    }
    const auto prepared = m_scalar.context();
    if (!prepared || !focusAndLocate(input, continuation) || m_scalar.context() != prepared
            || !prepared->admitted(m_library)) {
        return std::nullopt;
    }
    m_viewContext = prepared;
    const auto target = m_target;
    if (!publishSelection(continuation) || !viewTargetCurrent(target)) {
        return std::nullopt;
    }
    return std::make_pair(target, world);
}

bool SurfacePointSelection::viewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return m_viewContext && m_scalar.context() == m_viewContext && sameTarget(target, m_target)
            && m_viewContext->admitted(m_library) && bound() && m_surface.admitted() && m_token == 0
            && m_settings.getGlobalSettingValue(AppSettings::Tool) == Tools::Selector;
}

bool SurfacePointSelection::viewPointer(const PointInteractionContext& input, const MeshLibrary::LayerTarget& target) {
    previewPointer(input);
    const Continuation continuation(*this);
    if (!continuation.valid() || !viewTargetCurrent(target)) {
        return false;
    }
    m_input = input;
    m_surface.setPointer(input, pointWorldPosition(input, { 0.f, 1.f }));
    return continuation.valid() && viewTargetCurrent(target);
}

void SurfacePointSelection::finishView() {
    m_viewContext.reset();
    ++m_nextToken;
}

void SurfacePointSelection::viewChanged(const PointInteractionContext& context) {
    m_view = context;
    if (bound()) {
        auto input = m_input.value_or(context);
        input.bounds = context.bounds;
        input.zoom = context.zoom;
        m_input = input;
        m_frames.viewChanged(input, pointWorldPosition(input, { 0.f, 1.f }));
    }
}

SelectionOverlayPresentation::State SurfacePointSelection::selectionOverlay() const {
    return m_frames.overlay(m_highlightEdge, m_mouseOver);
}

void SurfacePointSelection::previewPointer(const PointInteractionContext& context, bool hovering) {
    if (context.bounds.width <= 0 || context.bounds.height <= 0 || !ViewportGeometry::isValidZoom(context.zoom)) {
        return;
    }
    m_previewPointer = pointWorldPosition(context, { 0.f, 1.f });
    if (hovering) {
        m_previewOver = true;
    }
}

void SurfacePointSelection::hover(const PointInteractionContext& context) {
    previewPointer(context, true);
    if (bound() && m_surface.admitted()) {
        m_input = context;
        m_mouseOver = true;
        const auto handle = m_frames.handle(context, pointWorldPosition(context, { 0.f, 1.f }));
        m_highlightEdge = handle.edge >= 0 ? handle.edge : handle.inside ? PanelState::MoveHandle : -1;
    }
}

SelectionCursorPresentation::Kind SurfacePointSelection::cursor() const {
    const auto keys = m_input ? m_input->pointer.modifiers : juce::ModifierKeys();
    if (const auto handle = SelectionCursorPresentation::handle(m_highlightEdge)) {
        return *handle;
    }
    const auto tool = m_settings.getGlobalSettingValue(AppSettings::Tool);
    if (const auto authoring = SelectionCursorPresentation::authoringTool(
            true, tool == Tools::Pencil, tool == Tools::Axe, keys.isRightButtonDown())) {
        return *authoring;
    }
    return SelectionCursorPresentation::resolve({ m_highlightEdge, m_frames.boxing(),
            keys.isShiftDown(), keys.isCommandDown() });
}

std::optional<AxeOverlayPresentation::Line> SurfacePointSelection::axePreview() const {
    return AxeOverlayPresentation::preview(m_settings.getGlobalSettingValue(AppSettings::Tool) == Tools::Axe,
            m_previewOver, m_previewPointer, m_axeRadius);
}

std::optional<float> SurfacePointSelection::wheelAxe(float deltaY, bool smooth, bool shift, bool command) {
    if (m_settings.getGlobalSettingValue(AppSettings::Tool) != Tools::Axe) {
        return std::nullopt;
    }
    const auto radius = AxeToolInteraction::wheelRadius(m_axeRadius, deltaY, smooth, shift, command);
    if (!radius) {
        return std::nullopt;
    }
    m_axeRadius = *radius;
    return m_axeRadius;
}

void SurfacePointSelection::leave() {
    m_mouseOver = false;
    m_previewOver = false;
}

void SurfacePointSelection::beforeTopology() {
    m_viewContext.reset();
    m_drag.abandon();
    m_frames.retire(m_target);
    ++m_lifetime->serial;
    m_token = 0;
    m_scalar.retireQuiet();
    m_surface.awaitStorageChange();
}

void SurfacePointSelection::detaching(const std::vector<VertCube*>& cubes, const std::vector<Vertex*>& vertices) {
    const std::unordered_set<Vertex*> removed(vertices.begin(), vertices.end());
    m_frames.retireElements(removed);
    auto& current = m_surface.selectionCurrent();
    if (removed.find(current.vertex) != removed.end()) {
        current.vertex = nullptr;
    }
    const std::unordered_set<VertCube*> removedCubes(cubes.begin(), cubes.end());
    m_surface.retireElements(removedCubes, removed);
    if (m_collision) {
        for (auto* cube : cubes) {
            m_collision->retireCube(cube);
        }
    }
    if (removedCubes.find(current.cube) != removedCubes.end()) {
        current.cube = nullptr;
    }
}

void SurfacePointSelection::retire() {
    m_viewContext.reset();
    m_topology.retire();
    m_drag.abandon();
    m_frames.retire(m_target);
    ++m_lifetime->serial;
    m_token = 0;
    m_scalar.retireQuiet();
    m_frames.clear();
    m_collision.reset();
    m_mesh = nullptr;
    m_target = {};
    m_selectedGroup = -1;
    m_input.reset();
    m_highlightEdge = -1;
    m_mouseOver = false;
}

}
