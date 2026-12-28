#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include <App/AuthoringToolState.h>
#include <App/CycleLayerGroups.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/PencilInteraction.h>
#include <Inter/PointListInteraction.h>
#include <Util/CycleEnums.h>

#include "CurveReshapeGesture.h"
#include "TimePointEditor.h"
#include "TimeAuthoredView.h"
#include "TimeEditSource.h"
#include "SelectionGesture.h"

namespace CycleQt {
namespace {

constexpr int group = LayerGroups::GroupTime;
const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

MeshSelectionGeometry::Viewport viewport(const TimePointEditor::Context& context) {
    return { context.bounds, context.zoom, context.bounds.width, context.bounds.height };
}

}

class TimePointEditor::Impl final {
public:
    Impl(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> changed,
         std::function<void(const MeshLibrary::LayerTarget&, int)> selectionChanged,
         TopologyRetiring topologyRetiring, BeforeDetaching beforeDetaching) :
            library          (repo.get<MeshLibrary>("MeshLibrary"))
        ,   settings         (repo.get<Settings>("Settings"))
        ,   audio            (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   tools            (repo)
        ,   history          (history)
        ,   edits            (history)
        ,   pointDrag        (history, edits, settings, dimensions, false)
        ,   membership       (repo, history, [this](const auto& binding, bool interactive) {
                return MeshPointMembership::Preparation { beforeTopology(binding, interactive), true };
            }, {}, {}, std::move(beforeDetaching))
        ,   pencil           (history, dimensions, [this](const auto& binding, auto fitted, auto prepared, auto morph) {
                return replacePencilRange(binding, std::move(fitted), std::move(prepared), morph);
            })
        ,   reshape          (history)
        ,   selection        (library, history, edits, { group, dimensions, true })
        ,   view             (repo, selection)
        ,   source           (repo, view, {
                [this](TimeGraphicSource::Status status) { refresh(status); },
                [this] { metadata(); }
            })
        ,   changed          (std::move(changed))
        ,   selectionChanged (std::move(selectionChanged))
        ,   topologyRetiring (std::move(topologyRetiring)) {
    }

    ~Impl() { source.retireQuiet(); }

    bool bound() const { return source.bound(); }
    bool admitted() const { return source.admitted(); }

    bool canEraseSelected() const {
        return admitted() && !library.getSelectedByType(group).empty();
    }

    Vertex2 worldPointer(const Context& context) { return view.worldPointer(context); }

    void viewChanged(const Context& context, bool notifying) {
        if (bound()) {
            view.viewChanged(context, notifying);
            metadata();
        }
    }

    MorphPosition interactionMorph() const { return source.interactionMorph(); }

    void metadata() {
        view.publish({ source.isPrepared(), bound(), editing(), inputToken, tools.selected(), pencil.publication() });
    }

    bool editing() const {
        return pointDrag.active() || reshape.active() || selection.active() || pencil.active();
    }

    bool beforeTopology(const MeshPointMembership::Binding& binding, bool interactive) {
        const auto operation = history.operation();
        const auto capturedToken = inputToken;
        const auto capturedSequence = nextInputToken;
        if (sameTarget(binding.target, source.target()) && binding.mesh == source.mesh()) {
            view.discardDisplay();
            source.retireContext();
            if (!operation.valid() || !sameTarget(binding.target, source.target()) || binding.mesh != source.mesh()
                    || inputToken != capturedToken || nextInputToken != capturedSequence
                    || (interactive ? (!admitted() || editing()) : !bound())) {
                return false;
            }
            view.cache().clearInteraction();
        }
        if (topologyRetiring) {
            topologyRetiring(binding);
        }
        return operation.valid() && library.isLayerTarget(binding.target);
    }

    bool topologyAlias(const MeshPointMembership::Binding& binding) const {
        return sameTarget(binding.target, source.target()) && binding.mesh == source.mesh();
    }

    bool beginExternalTopology(const MeshPointMembership::Binding& binding) {
        if (!topologyAlias(binding)) {
            return true;
        }
        if (inputToken != 0 || editing()) {
            return false;
        }
        source.retireQuiet();
        source.awaitPrepared();
        view.discardDisplay();
        view.cache().clearInteraction();
        selection.retire(binding.target);
        return true;
    }

    void externalTopologyStored(const MeshPointMembership::Binding& binding) {
        if (topologyAlias(binding)) {
            view.cache().indexStorage();
        }
    }

    void retireExternalCubes(const MeshPointMembership::Binding& binding, const std::vector<VertCube*>& cubes) const {
        if (topologyAlias(binding)) {
            if (const auto collision = source.collider()) {
                for (auto* cube : cubes) {
                    collision->retireCube(cube);
                }
            }
        }
    }

    void retire() {
        source.retireContext();
        pencil.abandon();
        pointDrag.abandon(true);
        reshape.abandon();
        restoreDetail();
        inputToken = 0;
        creationPending = false;
        selection.retire(source.target());
        view.retire();
        source.retire();
        source.publishSelection(false);
    }

    void awaitPrepared() {
        // Admission is pending; the queued producer owns the next numeric update.
        std::optional<MeshLibrary::LayerTarget> completedTarget;
        if (pencil.active() && view.context()) {
            if (const auto completed = pencil.finish(source.pencilContext(*view.context()), true)) {
                completedTarget = completed->binding.target;
            }
        }
        if (const auto completed = pointDrag.finish()) {
            completedTarget = completed->binding.target;
        }
        if (const auto completed = reshape.finish()) {
            completedTarget = completed->target.binding;
        }
        if (const auto completed = selection.finish(false)) {
            completedTarget = completed->binding.target;
        }
        inputToken = 0;
        restoreDetail();
        if (!bound()) {
            retire();
        } else {
            source.awaitPrepared();
            metadata();
        }
        if (completedTarget && changed) {
            changed({ *completedTarget });
        }
    }

    void refresh(TimeGraphicSource::Status status) {
        const auto next = source.inspect();
        if (!next) {
            retire();
            return;
        }
        if (status != TimeGraphicSource::Status::Ready && status != TimeGraphicSource::Status::Empty) {
            pencil.abandon();
            pointDrag.abandon(true);
            reshape.abandon();
            inputToken = 0;
            awaitPrepared();
            return;
        }
        const auto prepared = source.preparedCurrent();
        auto geometry = view.geometryChanged(prepared.snapshot, next->bindingChanged)
                ? view.takeGeometry(next->target, next->mesh, prepared.snapshot)
                : std::optional<PreparedMeshSelection::PreparedGeometry> {};
        if (next->bindingChanged) {
            const auto operation = history.operation();
            retire();
            const auto current = source.inspect();
            const auto currentPrepared = source.preparedCurrent();
            if (!operation.valid() || !current || !sameTarget(current->target, next->target)
                    || current->mesh != next->mesh
                    || &currentPrepared.snapshot.intercepts() != &prepared.snapshot.intercepts()) {
                return;
            }
            view.bind(next->target, next->mesh);
        }
        source.adopt(prepared, next->bindingChanged, std::move(geometry));
    }

    void refreshFacts() {
        if (!bound()) {
            retire();
        } else {
            source.refreshFacts();
        }
    }

    bool locate(const Context& context) { return view.locate(context, interactionMorph()); }

    bool hover(const Context& context) {
        if (!bound()) {
            retire();
            return false;
        }
        view.enter(context);
        if (!source.isPrepared() || editing()) {
            metadata();
            return false;
        }
        const bool changed = view.hover(context, interactionMorph());
        source.publishSelection(false);
        return changed;
    }

    PointListInteraction::SelectorAction action(const Context& context) {
        return view.action(context, settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
    }


    PointListInteraction::Selection selectionProposal(const Context& context) {
        Vertex* fallback = nullptr;
        if (view.cache().current().vertex == nullptr) {
            fallback = view.cache().fallback(worldPointer(context), interactionMorph());
        }
        return PointListInteraction::selection(library.getSelectedByType(group), view.cache().current().vertex, fallback,
                context.pointer.modifiers.isShiftDown());
    }

    std::optional<bool> beginDrag(const Context& context, const PointListInteraction::Selection& proposed) {
        const auto cached = view.cache().current();
        if (proposed.disposition == PointListInteraction::SelectionDisposition::Add) {
            view.cache().current().vertex = proposed.vertex;
        }
        const bool began = pointDrag.begin(source.dragBinding(), view.cache().current().vertex, view.cache().current().cube, source.dragContext(context, worldPointer(context)));
        if (!began) {
            view.cache().current() = cached;
            return std::nullopt;
        }
        const bool selectionMutated = PointListInteraction::applySelection(library.getSelectedByType(group), proposed);
        if (context.pointer.modifiers.isShiftDown()) {
            selection.refreshBox(view.selectionContext(context));
        }
        source.publishSelection(true);
        locate(context);
        pointDrag.setCurrent(view.cache().current().vertex, view.cache().current().cube);
        return selectionMutated;
    }

    std::optional<bool> beginReshape(const Context& context) {
        const auto cached = view.cache().current();
        locate(context);
        const auto captured = source.coordinateTarget(source.target(), view.cache().current().vertex);
        if (!reshape.begin({ source.target(), source.mesh(), view.cache().current().interceptIndex, captured.resolve }, worldPointer(context).y)) {
            view.cache().current() = cached;
            return std::nullopt;
        }
        return false;
    }

    std::optional<bool> beginCreation(const Context& context) {
        const auto operation = history.operation();
        const auto world = worldPointer(context);
        const auto prepared = view.cache().snapshot();
        const auto created = membership.create({ source.target(), source.mesh() },
                { { world.x, world.y, 0.f, prepared.intercepts().size(), false },
                  dimensions, prepared, world, interactionMorph(), viewport(context), source.collider() });
        if (!operation.valid() || !admitted()) {
            return std::nullopt;
        }
        if (created) {
            view.cache().indexStorage();
            view.cache().current().vertex = created->vertex;
            view.cache().current().cube = created->cube;
        } else {
            locate(context);
        }
        const auto origin = created ? MeshPointDrag::Origin::Created : MeshPointDrag::Origin::RejectedCreation;
        if (!pointDrag.begin(source.dragBinding(), view.cache().current().vertex, view.cache().current().cube,
                source.dragContext(context, worldPointer(context)), origin)) {
            return std::nullopt;
        }
        creationPending = created.has_value();
        return true;
    }

    bool completeCreation(const Context& context, const SessionHistory::Operation& operation) {
        const auto captured = source.target();
        const auto token = inputToken;
        const bool inserted = std::exchange(creationPending, false);
        const bool prepared = inserted && source.prepareBound();
        if (!operation.valid() || !sameTarget(captured, source.target()) || inputToken != token || !editing()) {
            return false;
        }
        locate(context);
        pointDrag.setCurrent(view.cache().current().vertex, view.cache().current().cube);
        if (!prepared) {
            source.publishSelection(true);
        } else {
            source.publishSelection(false);
        }
        if (operation.valid() && inserted && changed) {
            changed({ source.target(), prepared, true });
        }
        return operation.valid() && admitted();
    }

    std::optional<bool> beginGroup(const Context& context, bool marquee) {
        source.prepareSelectedFrames();
        auto binding = source.selectionBinding();
        const auto input = view.selectionContext(context);
        return (marquee ? selection.beginMarquee(std::move(binding), input)
                        : selection.beginHandle(std::move(binding), input, view.highlightedEdge()))
                ? std::optional<bool>(false) : std::nullopt;
    }

    std::optional<bool> beginPencil(const Context& context) {
        const auto intent = PencilInteraction::action(context.pointer.leftButtonDown, context.pointer.rightButtonDown,
                settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
        if (intent == PencilInteraction::Action::Idle || !pencil.begin(source.pencilBinding(), worldPointer(context), intent)) {
            return std::nullopt;
        }
        locate(context);
        return false;
    }

    bool replacePencilRange(const MeshPencil::Binding& binding, std::vector<Intercept> fitted,
                           Rasterization::SnapshotView prepared, MorphPosition morph) {
        const auto capturedToken = inputToken;
        return membership.replaceRange({ binding.target, binding.mesh },
                { dimensions, std::move(prepared), std::move(fitted), morph }, source.collider(),
                [this, capturedToken, captured = binding.target, capturedMesh = binding.mesh] {
            return inputToken == capturedToken && sameTarget(captured, source.target()) && source.mesh() == capturedMesh && admitted();
        });
    }

    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& onAccepted) {
        const auto operation = history.operation();
        if (!admitted() || editing() || history.active()
                || (tools.selected() != Tools::Selector && tools.selected() != Tools::Pencil)) {
            return 0;
        }
        view.ensureView(context);
        view.setRightButton(context.pointer.rightButtonDown);
        const bool painting = tools.selected() == Tools::Pencil;
        const auto intent = painting ? PointListInteraction::SelectorAction::Idle : action(context);
        if (!painting && !context.pointer.leftButtonDown && context.pointer.rightButtonDown) {
            view.suppressCurve();
        }
        std::optional<bool> selectionMutated;
        if (painting) {
            selectionMutated = beginPencil(context);
        } else if (intent == PointListInteraction::SelectorAction::ClearSelection) {
            clearSelection();
            return 0;
        }
        if (!painting && (intent == PointListInteraction::SelectorAction::BoxSelect
                || intent == PointListInteraction::SelectorAction::DragCorner)) {
            selectionMutated = beginGroup(context, intent == PointListInteraction::SelectorAction::BoxSelect);
        } else if (intent == PointListInteraction::SelectorAction::Reshape) {
            selectionMutated = beginReshape(context);
        } else if (intent == PointListInteraction::SelectorAction::Select) {
            selectionMutated = beginSelection(context);
        } else if (intent == PointListInteraction::SelectorAction::Create) {
            selectionMutated = beginCreation(context);
        }
        if (!selectionMutated) {
            return 0;
        }
        const auto capturedToken = inputToken = ++nextInputToken;
        source.publishSelection(false);
        if (onAccepted) {
            onAccepted(capturedToken);
        }
        if (!operation.valid() || !editing() || inputToken != capturedToken || !admitted()) {
            return 0;
        }
        if (intent == PointListInteraction::SelectorAction::Create && !completeCreation(context, operation)) {
            return 0;
        }
        if (*selectionMutated && selectionChanged) {
            selectionChanged(source.target(), view.cache().selectedIndex());
        }
        return capturedToken;
    }

    std::optional<bool> beginSelection(const Context& context) {
        const auto proposed = selectionProposal(context);
        return proposed.disposition != PointListInteraction::SelectionDisposition::None
                ? beginDrag(context, proposed) : std::nullopt;
    }

    void restoreDetail() {
        if (reducedDetail) {
            source.setParameterDetail(false);
            reducedDetail = false;
        }
    }

    bool drag(const Context& context, const SessionHistory::Operation& operation) {
        if (!admitted() || !editing()) {
            return false;
        }
        view.retainContext(context);
        if (pencil.active()) {
            return dragPencil(context, operation);
        }
        if (selection.active()) {
            return dragGroup(context, operation);
        }
        if (reshape.active()) {
            return dragReshape(context, operation);
        }
        const auto capturedToken = inputToken;
        const auto capturedSequence = nextInputToken;
        const auto capturedTarget = source.target();
        auto* capturedMesh = source.mesh();
        const auto ownsInput = [&] {
            return operation.valid() && inputToken == capturedToken && nextInputToken == capturedSequence
                    && sameTarget(source.target(), capturedTarget) && source.mesh() == capturedMesh;
        };
        MeshPointDrag::Movement movement;
        {
            const juce::ScopedLock gate(audio.getLock());
            movement = pointDrag.update(source.dragContext(context, worldPointer(context)), [&] {
                source.prepareSelectedFrames();
                source.prepareContext();
                if (!ownsInput() || !admitted() || !pointDrag.active()) {
                    return false;
                }
                source.notify();
                return ownsInput() && admitted() && pointDrag.active();
            });
        }
        if (!movement.valid) {
            if (ownsInput()) {
                retire();
            }
            return false;
        }
        if (!ownsInput() || !admitted()) {
            return false;
        }
        const auto phase = source.effects(PointListInteraction::Phase::Movement,
                movement.prepareLocal, movement.firstMove, movement.loweredDetail);
        return applyMovementEffects(phase, movement.selectedAdded != nullptr, operation, false);
    }

    bool dragPencil(const Context& context, const SessionHistory::Operation& operation) {
        MeshPencil::Movement movement;
        {
            const juce::ScopedLock gate(audio.getLock());
            movement = pencil.update(worldPointer(context), source.pencilContext(context));
        }
        if (!movement.valid) {
            retire();
            return false;
        }
        if (!movement.prepareLocal) {
            source.publishSelection(false);
            if (changed) {
                changed({ source.target() });
            }
            return operation.valid();
        }
        return applyMovementEffects(source.effects(PointListInteraction::Phase::Movement,
                true, movement.firstMove, false), false, operation);
    }

    bool dragGroup(const Context& context, const SessionHistory::Operation& operation) {
        SelectionGesture::Movement movement;
        {
            const juce::ScopedLock gate(audio.getLock());
            movement = selection.update(view.selectionContext(context));
        }
        if (!movement.valid) {
            return false;
        }
        if (selection.boxing()) {
            source.publishSelection(true);
            source.prepareContext();
            source.notify();
            if (selectionChanged && operation.valid()) {
                selectionChanged(source.target(), view.cache().selectedIndex());
            }
            if (changed && operation.valid()) {
                changed({ source.target() });
            }
            return operation.valid();
        }
        const auto phase = source.effects(PointListInteraction::Phase::Movement,
                movement.prepareLocal, movement.firstMove, movement.loweredDetail);
        return applyMovementEffects(phase, false, operation);
    }

    bool applyMovementEffects(const PointListInteraction::Effects& phase, bool selectionMutated,
                              const SessionHistory::Operation& operation, bool summarize = true) {
        if (phase.reduceDetail) {
            source.setParameterDetail(true);
            reducedDetail = true;
        }
        const bool prepared = phase.prepareLocal && source.prepareBound();
        if (!prepared) {
            source.publishSelection(true);
        }
        if (selectionMutated && selectionChanged) {
            selectionChanged(source.target(), view.cache().selectedIndex());
        }
        if (!operation.valid()) {
            return false;
        }
        if (selectionMutated && summarize) {
            source.prepareContext();
            source.notify();
        }
        if (!operation.valid()) {
            return false;
        }
        if (changed) {
            changed({ source.target(), prepared, phase.globalRefresh });
        }
        return operation.valid();
    }

    bool dragReshape(const Context& context, const SessionHistory::Operation& operation) {
        CurveReshapeGesture::Movement movement;
        {
            const juce::ScopedLock gate(audio.getLock());
            const auto moving = source.reshapeTargets(*reshape.target(), context);
            if (!moving) {
                retire();
                return false;
            }
            movement = reshape.update(worldPointer(context).y, context.zoom.h, view.cache().snapshot(), *moving);
            if (!movement.valid) {
                return false;
            }
            if (movement.frameMissing) {
                return operation.valid();
            }
            PointListInteraction::applySelection(library.getSelectedByType(group),
                    { PointListInteraction::SelectionDisposition::Replace, movement.vertex });
            selection.resetBox();
        }
        const auto phase = source.effects(PointListInteraction::Phase::Movement,
                movement.changed, movement.firstMove, true);
        return applyMovementEffects(phase, true, operation);
    }

    bool finishInput(bool captureLost = true) {
        const auto operation = history.operation();
        if (pencil.active()) {
            return finishPencil(operation, captureLost);
        }
        if (selection.active()) {
            return finishGroup(operation);
        }
        if (reshape.active()) {
            return finishReshape(operation);
        }
        const auto completed = pointDrag.finish();
        if (!completed) {
            return false;
        }
        inputToken = 0;
        if (completed->clickOnly && !completed->creationOrigin && view.context() && bound()) {
            selection.refreshBox(view.selectionContext(*view.context()));
        }
        const auto release = source.effects(PointListInteraction::Phase::Release,
                completed->releaseIntent, false, completed->loweredDetail);
        const auto recorded = PointListInteraction::effects(PointListInteraction::Phase::History,
                { false, false, false, false, false, false, completed->recorded });
        if (release.restoreDetail && bound()) {
            source.setParameterDetail(false);
            reducedDetail = false;
        }
        const bool prepared = completed->accepted && completed->prepareLocal && source.prepareBound();
        if (!prepared) {
            if (bound()) {
                source.publishSelection(true);
            } else {
                retire();
            }
        }
        if (changed) {
            changed({ completed->binding.target, prepared,
                      completed->accepted && (release.globalRefresh || recorded.globalRefresh) });
        }
        if (operation.valid() && completed->clickOnly && bound()) {
            source.prepareContext();
            source.notify();
        }
        return completed->accepted && operation.valid();
    }

    bool finishPencil(const SessionHistory::Operation& operation, bool captureLost) {
        if (!bound() || (!captureLost && !admitted()) || !view.context()) {
            retire();
            return false;
        }
        const auto capturedToken = inputToken;
        const auto capturedTarget = source.target();
        auto* capturedMesh = source.mesh();
        std::optional<MeshPencil::Completion> completed;
        if (pencil.creating()) {
            completed = pencil.finish(source.pencilContext(*view.context()), captureLost);
        } else {
            const juce::ScopedLock gate(audio.getLock());
            completed = pencil.finish(source.pencilContext(*view.context()), captureLost);
        }
        if (!operation.valid()) {
            return false;
        }
        if (!completed || inputToken != capturedToken || !sameTarget(capturedTarget, source.target()) || source.mesh() != capturedMesh) {
            return false;
        }
        inputToken = 0;
        const auto phase = source.effects(PointListInteraction::Phase::Release, completed->releaseIntent, false, false);
        const auto recorded = PointListInteraction::effects(PointListInteraction::Phase::History,
                { false, false, false, false, false, false, completed->recorded });
        if (phase.restoreDetail && bound()) {
            source.setParameterDetail(false);
        }
        if (completed->membershipChanged) {
            return completeTopology({ completed->binding.target, completed->binding.mesh }, true, operation);
        }
        const bool prepared = completed->accepted && completed->prepareLocal && source.prepareBound();
        if (!prepared) {
            source.publishSelection(true);
        }
        if (operation.valid() && changed) {
            changed({ completed->binding.target, prepared,
                      completed->accepted && (phase.globalRefresh || recorded.globalRefresh) });
        }
        return completed->accepted && operation.valid();
    }

    bool finishGroup(const SessionHistory::Operation& operation) {
        const auto completed = selection.finish(false, view.context()
                ? std::optional<SelectionGesture::Context>(view.selectionContext(*view.context())) : std::nullopt);
        if (!completed) {
            return false;
        }
        inputToken = 0;
        const auto phase = source.effects(PointListInteraction::Phase::Release,
                completed->releaseIntent, false, completed->loweredDetail);
        if (phase.restoreDetail && bound()) {
            source.setParameterDetail(false);
            reducedDetail = false;
        }
        const bool prepared = completed->accepted && completed->prepareLocal && source.prepareBound();
        if (!prepared) {
            source.publishSelection(true);
        }
        source.prepareContext();
        source.notify();
        if (operation.valid() && changed) {
            changed({ completed->binding.target, prepared, phase.globalRefresh || completed->recorded });
        }
        return completed->accepted && operation.valid();
    }

    bool finishReshape(const SessionHistory::Operation& operation) {
        const auto completed = reshape.finish();
        if (!completed) {
            return false;
        }
        inputToken = 0;
        const auto phase = source.effects(PointListInteraction::Phase::Release,
                completed->changed, false, completed->loweredDetail);
        if (phase.restoreDetail && bound()) {
            source.setParameterDetail(false);
            reducedDetail = false;
        }
        const bool prepared = phase.prepareLocal && source.prepareBound();
        if (!prepared) {
            source.publishSelection(true);
        }
        if (changed) {
            changed({ completed->target.binding, prepared, phase.globalRefresh });
        }
        return operation.valid();
    }

    bool release(const Context& context) {
        if (pencil.active()) {
            viewChanged(context, false);
        } else {
            view.ensureView(context);
        }
        return finishInput(false);
    }

    bool completeTopology(const MeshPointMembership::Binding& captured, bool removal,
                          const SessionHistory::Operation& operation) {
        const bool selected = sameTarget(captured.target, source.target()) && source.mesh() == captured.mesh && bound();
        bool prepared = false;
        if (selected) {
            if (removal) {
                selection.resetBox();
                view.clearHighlight();
            }
            view.cache().indexStorage();
            prepared = source.prepareBound();
            if (!operation.valid() || !sameTarget(captured.target, source.target()) || !bound()) {
                return false;
            }
            if (view.context()) {
                locate(*view.context());
            }
            source.publishSelection(true);
            source.prepareContext();
            source.notify();
        }
        if (operation.valid() && selectionChanged) {
            selectionChanged(captured.target, selected ? view.cache().selectedIndex() : -1);
        }
        if (operation.valid() && changed) {
            changed({ captured.target, prepared, true });
        }
        return operation.valid();
    }

    bool eraseSelected() {
        const auto operation = history.operation();
        const MeshPointMembership::Binding captured { source.target(), source.mesh() };
        if (!canEraseSelected()) {
            return false;
        }
        if (editing() && !finishInput()) {
            return false;
        }
        if (!operation.valid() || !sameTarget(captured.target, source.target()) || source.mesh() != captured.mesh
                || !admitted() || editing() || history.active()
                || !membership.eraseSelected(captured, source.collider())) {
            return false;
        }
        return completeTopology(captured, true, operation);
    }

    bool prepareReplay() {
        const auto operation = history.operation();
        if (const auto replayed = membership.takeReplayedTarget()) {
            return completeTopology(replayed->binding, replayed->removal, operation);
        }
        auto replayed = pencil.takeReplayedTarget();
        if (!replayed) {
            replayed = pointDrag.takeReplayedTarget();
        }
        if (!replayed || !replayed->binding || !replayed->resolve || replayed->resolve() == nullptr) {
            return false;
        }
        const auto captured = *replayed->binding;
        const bool prepared = sameTarget(captured, source.target()) && source.prepareBound();
        if (changed) {
            changed({ captured, prepared, true });
        }
        return operation.valid();
    }

    bool clearSelection(bool literal = false) {
        const auto operation = history.operation();
        const auto captured = source.target();
        auto* capturedMesh = source.mesh();
        const auto token = inputToken;
        if (!admitted() || (!literal && library.getSelectedByType(group).empty() && !selection.active())) {
            return false;
        }
        if (literal) {
            selection.deselectAll();
        } else {
            selection.clearSelection();
        }
        source.publishSelection(true);
        if (!operation.valid() || !sameTarget(captured, source.target()) || source.mesh() != capturedMesh || !bound()) {
            return false;
        }
        if (selectionChanged) {
            selectionChanged(captured, -1);
        }
        if (operation.valid() && sameTarget(captured, source.target()) && source.mesh() == capturedMesh && inputToken == token && bound()) {
            source.prepareContext();
            source.notify();
        }
        return operation.valid();
    }

    MeshLibrary& library;
    Settings& settings;
    SynthAudioSource& audio;
    AuthoringToolState tools;
    SessionHistory& history;
    VertexCoordinateEdits edits;
    MeshPointDrag pointDrag;
    MeshPointMembership membership;
    MeshPencil pencil;
    CurveReshapeGesture reshape;
    SelectionGesture selection;
    TimeAuthoredView view;
    TimeEditSource source;
    std::function<void(const Change&)> changed;
    std::function<void(const MeshLibrary::LayerTarget&, int)> selectionChanged;
    TopologyRetiring topologyRetiring;
    bool reducedDetail {};
    bool creationPending {};
    std::uint64_t nextInputToken {};
    std::uint64_t inputToken {};
};

TimePointEditor::TimePointEditor(SingletonRepo& repo, SessionHistory& history,
        std::function<void(const Change&)> changed, std::function<void(const MeshLibrary::LayerTarget&, int)> selectionChanged,
        TopologyRetiring topologyRetiring, BeforeDetaching beforeDetaching) :
        impl (std::make_unique<Impl>(repo, history, std::move(changed),
                                    std::move(selectionChanged), std::move(topologyRetiring), std::move(beforeDetaching))) {
    impl->source.setEraseCommand({ [this] { return canEraseSelected(); }, [this] { return eraseSelected(); } });
}

TimePointEditor::~TimePointEditor() = default;

void TimePointEditor::refresh(TimeGraphicSource::Status status) {
    const auto operation = impl->history.operation();
    impl->refresh(status);
}

void TimePointEditor::awaitPrepared() {
    const auto operation = impl->history.operation();
    impl->awaitPrepared();
}

void TimePointEditor::refreshFacts() {
    const auto operation = impl->history.operation();
    impl->refreshFacts();
}

void TimePointEditor::refreshPresentationMetadata() {
    impl->metadata();
}

void TimePointEditor::refreshLinkedSelection() {
    if (!impl->admitted()) {
        return;
    }
    impl->view.cache().retainFramesForCurrentSelection();
    impl->view.cache().copySelectionCoordinates(false);
    impl->view.publishSelection(true);
}

bool TimePointEditor::retainCoordinatePreparation() {
    return impl->view.cache().retainCoordinatePreparation();
}

bool TimePointEditor::beginExternalTopology(const MeshPointMembership::Binding& binding) {
    return impl->beginExternalTopology(binding);
}

void TimePointEditor::externalTopologyStored(const MeshPointMembership::Binding& binding) {
    impl->externalTopologyStored(binding);
}

void TimePointEditor::retireExternalCubes(const MeshPointMembership::Binding& binding,
                                         const std::vector<VertCube*>& cubes) {
    impl->retireExternalCubes(binding, cubes);
}

VertexCoordinateEdits::Target TimePointEditor::captureCoordinateTarget(Vertex* vertex) const {
    return impl->source.captureCoordinateTarget(vertex);
}

TimePointEditor::Product TimePointEditor::prepareDisplay(const TimeGraphicSource::Publication& publication) {
    const auto binding = impl->source.inspect();
    if (!binding) {
        impl->view.discardDisplay();
        return {};
    }
    if (publication.status != TimeGraphicSource::Status::Ready
            && publication.status != TimeGraphicSource::Status::Empty) {
        return impl->view.retainedDisplay(binding->target, binding->mesh);
    }
    return impl->view.prepareDisplay(binding->target, binding->mesh, publication.snapshot);
}

bool TimePointEditor::presentationVisible() const {
    return impl->source.inspect() && impl->view.presentationVisible();
}

TimePointEditor::Product TimePointEditor::product() const { return impl->view.product(); }
TimePointEditor::Counts TimePointEditor::operationCounts() const {
    Counts result;
    static_cast<PreparedMeshSelection::Counts&>(result) = impl->view.cache().operationCounts();
    result.targetLookups = impl->source.targetLookupCount();
    result.selectionVisits = impl->selection.indexVisits();
    result.group = impl->selection.operationCounts();
    result.drag = impl->pointDrag.operationCounts();
    result.membership = impl->membership.operationCounts();
    result.pencil = impl->pencil.operationCounts();
    result.reshapeWrites = impl->reshape.writeCount();
    result.boundPreparations = impl->source.boundPreparations();
    return result;
}
bool TimePointEditor::hover(const Context& context) {
    const auto operation = impl->history.operation();
    impl->view.pointerFeedback().begin();
    return impl->hover(context);
}
std::uint64_t TimePointEditor::press(const Context& context, const std::function<void(std::uint64_t)>& onAccepted) {
    const auto operation = impl->history.operation();
    impl->view.pointerFeedback().begin();
    const auto token = impl->press(context, onAccepted);
    if (operation.valid() && impl->admitted()) {
        impl->source.prepareContext();
        impl->source.notify(true);
    }
    return operation.valid() ? token : 0;
}
bool TimePointEditor::drag(const Context& context) {
    const auto operation = impl->history.operation();
    impl->view.pointerFeedback().begin();
    const bool accepted = impl->drag(context, operation);
    if (accepted && operation.valid()) {
        impl->view.pointerFeedback().accept();
    }
    return accepted;
}
bool TimePointEditor::release(const Context& context) {
    impl->view.pointerFeedback().begin();
    return impl->release(context);
}
bool TimePointEditor::finishInput() {
    impl->view.pointerFeedback().begin();
    return impl->finishInput();
}
PointPointerFeedback TimePointEditor::pointerFeedback() const {
    auto feedback = impl->view.pointerFeedback();
    feedback.admitted = feedback.admitted && impl->bound();
    return feedback;
}
MeshPointHoverView TimePointEditor::hoverView() const {
    const bool valid = impl->admitted();
    return { impl->source.target(), impl->source.mesh(),
             valid ? impl->view.cache().cubeIndexOf(impl->view.cache().current().cube) : -1,
             impl->view.pointerPosition(), valid, valid ? impl->view.cache().current().vertex : nullptr };
}
MeshPointStorageView TimePointEditor::storageView() const {
    return impl->source.storageView();
}
bool TimePointEditor::locateLinked(Vertex2 pointer, const MeshSelectionGeometry::Viewport& view) {
    if (!impl->admitted() || view.normalizationWidth <= 0 || view.normalizationHeight <= 0
            || !ViewportGeometry::isValidZoom(view.zoom)) {
        return false;
    }
    const bool changed = impl->view.locateLinked(pointer, view, impl->interactionMorph());
    impl->source.publishSelection(false);
    return changed;
}
std::optional<MeshLibrary::LayerTarget> TimePointEditor::captureViewTarget(const Context& context) {
    const auto operation = impl->history.operation();
    impl->view.pointerFeedback().begin();
    if (!isViewTargetCurrent(impl->source.target())
            || impl->action(context) != PointListInteraction::SelectorAction::MiddleZoom) {
        return {};
    }
    const auto captured = impl->source.target();
    const auto sequence = impl->view.pointerFeedback().sequence;
    if (!impl->source.context()) {
        impl->source.prepareContext();
    }
    if (!operation.valid()) {
        return {};
    }
    impl->source.notify(true);
    if (!operation.valid() || !isViewTargetCurrent(captured)
            || impl->view.pointerFeedback().sequence != sequence) {
        return {};
    }
    return captured;
}
bool TimePointEditor::isViewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return sameTarget(target, impl->source.target()) && impl->admitted() && !impl->editing()
            && impl->tools.selected() == Tools::Selector;
}
bool TimePointEditor::viewPointer(const Context& context, const MeshLibrary::LayerTarget& target) {
    return impl->view.viewPointer(context, isViewTargetCurrent(target));
}
void TimePointEditor::directViewChanged(const Context& context) { impl->viewChanged(context, false); }
void TimePointEditor::notifyingViewChanged(const Context& context) { impl->viewChanged(context, true); }
bool TimePointEditor::prepareReplay() { return impl->prepareReplay(); }
bool TimePointEditor::editing() const { return impl->editing(); }
void TimePointEditor::setScalarObserver(VertexScalarContext::Observer observer) {
    impl->source.observe(std::move(observer));
}
std::shared_ptr<const VertexScalarContext> TimePointEditor::scalarContext() const { return impl->source.context(); }
bool TimePointEditor::clearSelection() {
    impl->view.pointerFeedback().begin();
    return impl->clearSelection();
}
bool TimePointEditor::deselectAll() {
    impl->view.pointerFeedback().begin();
    return impl->clearSelection(true);
}
bool TimePointEditor::eraseSelected() {
    impl->view.pointerFeedback().begin();
    return impl->eraseSelected();
}

bool TimePointEditor::canEraseSelected() const { return impl->canEraseSelected(); }
void TimePointEditor::retire() {
    const auto operation = impl->history.operation();
    impl->retire();
}

void TimePointEditor::leave() {
    impl->view.pointerFeedback().begin();
    impl->view.leave();
    impl->metadata();
}

}
