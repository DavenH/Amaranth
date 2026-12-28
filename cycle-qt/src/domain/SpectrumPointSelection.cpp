#include <algorithm>
#include <optional>
#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>
#include <Inter/MeshClickSelection.h>
#include <Inter/MeshSelectionRelease.h>
#include <Inter/MorphPositioner.h>
#include <Inter/PencilInteraction.h>
#include <Inter/PointListInteraction.h>
#include <UI/Presentation/SpectrumAuthoringPresentation.h>
#include <Util/CycleEnums.h>

#include "SpectrumPointSelection.h"
#include "SpectrumEditGestures.h"
#include "SpectrumTopology.h"
#include "SessionHistory.h"

namespace CycleQt {
namespace {

const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
const SpectrumAuthoringPresentation::Style style;

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

MeshSelectionGeometry::Viewport viewport(const PointInteractionContext& context) {
    return { context.bounds, context.zoom, context.bounds.width, context.bounds.height };
}

bool validView(const PointInteractionContext& context) {
    return context.bounds.width > 0 && context.bounds.height > 0 && ViewportGeometry::isValidZoom(context.zoom);
}

bool supportedAction(PointListInteraction::SelectorAction action) {
    return action == PointListInteraction::SelectorAction::Select
            || action == PointListInteraction::SelectorAction::Create
            || action == PointListInteraction::SelectorAction::Reshape
            || action == PointListInteraction::SelectorAction::BoxSelect
            || action == PointListInteraction::SelectorAction::DragCorner
            || action == PointListInteraction::SelectorAction::ClearSelection;
}

}

class SpectrumPointSelection::Impl final {
public:
    struct Lifetime {
        Impl* owner {};
        std::uint64_t serial {};
    };

    struct Continuation {
        explicit Continuation(Impl& owner) :
                lifetime  (owner.lifetime)
            ,   serial    (lifetime->serial)
            ,   token     (owner.inputToken)
            ,   operation (owner.history.operation()) {
        }

        [[nodiscard]] bool matchesReceipt() const {
            auto* owner = lifetime->owner;
            return owner != nullptr && lifetime->serial == serial && owner->inputToken == token;
        }

        [[nodiscard]] bool alive() const { return operation.valid() && matchesReceipt(); }
        [[nodiscard]] bool valid() const { return alive() && lifetime->owner->bound(); }

        void endCompletion() const {
            if (matchesReceipt()) {
                lifetime->owner->completing = false;
            }
        }

        void abandon() const {
            auto* owner = lifetime->owner;
            if (owner != nullptr && owner->inputToken == token) {
                owner->gestures.abandonQuiet();
                owner->inputToken = 0;
                owner->completing = false;
                owner->publish();
            }
        }

        std::shared_ptr<Lifetime> lifetime;
        std::uint64_t serial;
        std::uint64_t token;
        SessionHistory::Operation operation;
    };

    Impl(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> completed,
         std::function<bool()> opposite, TopologyRetiring topologyRetiring, BeforeDetaching beforeDetaching) :
            library          (repo.get<MeshLibrary>("MeshLibrary"))
        ,   settings         (repo.get<Settings>("Settings"))
        ,   positioner       (repo.getMorphPosition())
        ,   history          (history)
        ,   audio            (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   points           (library, dimensions, false, style.cyclicLines)
        ,   gestures         (library, history, settings, dimensions, audio.getLock(),
                        [this](const auto& binding, auto fitted, auto snapshot, auto morph) {
            return replacePencilRange(binding, std::move(fitted), std::move(snapshot), morph);
        })
        ,   view             (repo, points, gestures.selection())
        ,   topology         (repo, history, points, [this](const auto& binding, bool interactive) {
            return MeshPointMembership::Preparation { beforeTopology(binding, interactive), true };
        }, std::move(beforeDetaching))
        ,   completed        (std::move(completed))
        ,   topologyRetiring (std::move(topologyRetiring))
        ,   lifetime         (std::make_shared<Lifetime>())
        ,   source           (repo, points, view, {
            [held = lifetime](const Prepared& next) {
                auto* owner = held->owner;
                if (owner == nullptr) {
                    return false;
                }
                owner->adopt(next);
                return held->owner != nullptr;
            }, [held = lifetime](bool selectionChanged) {
                if (auto* owner = held->owner) {
                    owner->publish(selectionChanged);
                }
            }, std::move(opposite),
            [callback = this->completed](const auto& target, bool prepared, bool global) {
                if (callback) {
                    callback({ target, prepared, global, false });
                }
            }
        }) {
        lifetime->owner = this;
        source.setEraseCommand({ [held = lifetime] {
            return held->owner != nullptr && held->owner->canEraseSelected();
        }, [held = lifetime] {
            return held->owner != nullptr && held->owner->eraseSelected();
        } });
    }

    ~Impl() {
        lifetime->owner = nullptr;
        source.retire();
        source.retireContext();
    }

    bool displayBound() const { return source.displayBound(); }
    bool bound() const { return source.bound(); }
    bool admitted() const { return source.admitted(); }

    MeshSelectionGeometry::Links linking() const { return source.links(); }

    MorphPosition interactionMorph() const { return source.interactionMorph(); }
    PointListInteraction::SelectorAction action(const Context& context) const {
        return view.action(context, settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
    }

    bool editingAvailable(const Context& context) const {
        const int tool = settings.getGlobalSettingValue(AppSettings::Tool);
        if (tool == Tools::Pencil) {
            return PencilInteraction::action(context.pointer.leftButtonDown, context.pointer.rightButtonDown,
                    settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1) != PencilInteraction::Action::Idle;
        }
        return tool == Tools::Selector && supportedAction(action(context));
    }

    void publish(bool selectionChanged = false) {
        const bool valid = admitted();
        const int tool = settings.getGlobalSettingValue(AppSettings::Tool);
        const bool pencil = tool == Tools::Pencil;
        const bool authoring = valid && (tool == Tools::Selector || pencil);
        bool leftAvailable = authoring;
        bool rightAvailable = authoring;
        if (authoring && view.context()) {
            auto candidate = *view.context();
            candidate.pointer.middleButtonDown = false;
            candidate.pointer.leftButtonDown = true;
            candidate.pointer.rightButtonDown = false;
            leftAvailable = editingAvailable(candidate);
            candidate.pointer.leftButtonDown = false;
            candidate.pointer.rightButtonDown = true;
            rightAvailable = editingAvailable(candidate);
        }
        view.publish({ valid, displayBound(), inputToken, leftAvailable, rightAvailable,
                       tool, gestures.pencilPath() }, selectionChanged);
    }

    void retire() {
        ++lifetime->serial;
        source.retire();
        gestures.abandonQuiet();
        inputToken = 0;
        completing = false;
        source.awaitPrepared();
        view.retire();
        topology.retire();
        publish(true);
        source.retireContext();
    }

    void awaitPrepared() {
        if ((!gestures.captured() && !completing) || !bound()) {
            ++lifetime->serial;
            if (inputToken != 0) {
                gestures.abandonQuiet();
            }
            inputToken = 0;
            completing = false;
        }
        source.awaitPrepared();
        publish();
    }

    bool prepareFrames() {
        gestures.prepareFrames(points.current(), interactionMorph(), linking());
        points.prepareSelectedFrames(linking(), positioner.getMorphPosition());
        gestures.captureGroupBasis(points.selectionPivots(positioner.getMorphPosition()));
        return publishSelected();
    }

    bool prepareSelected() {
        points.prepareSelectedFrames(linking(), positioner.getMorphPosition());
        return publishSelected();
    }

    bool publishSelected() {
        view.copySelectionCoordinates(true);
        publish(true);
        if (!bound()) {
            return true;
        }
        const Continuation continuation(*this);
        source.prepareContext();
        return continuation.valid();
    }

    static bool notify(const Continuation& continuation, bool focused) {
        if (!continuation.valid()) {
            return false;
        }
        auto* owner = continuation.lifetime->owner;
        owner->source.notify(focused);
        return continuation.valid();
    }

    bool beforeTopology(const MeshPointMembership::Binding& binding, bool interactive) {
        const Continuation continuation(*this);
        const auto callback = topologyRetiring;
        const bool displayed = sameTarget(binding.target, points.target()) && binding.mesh == points.mesh();
        if (displayed) {
            source.retireContext();
            if (!continuation.valid() || (interactive && !admitted())) {
                return false;
            }
            if (!gestures.clearPreparedFrames()) {
                return false;
            }
            points.clearInteraction();
        }
        if (callback) {
            callback(binding);
        }
        if (!continuation.alive()) {
            return false;
        }
        auto* owner = continuation.lifetime->owner;
        return owner->library.isLayerTarget(binding.target)
                && (!displayed || (interactive ? owner->admitted() : owner->bound()));
    }

    bool topologyAlias(const MeshPointMembership::Binding& binding) const {
        return sameTarget(binding.target, points.target()) && binding.mesh == points.mesh();
    }

    bool beginExternalTopology(const MeshPointMembership::Binding& binding) {
        if (!topologyAlias(binding)) {
            return true;
        }
        if (inputToken != 0 || completing || gestures.captured() || !gestures.clearPreparedFrames()) {
            return false;
        }
        source.retireQuiet();
        source.awaitPrepared();
        points.clearInteraction();
        view.resetBox();
        return true;
    }

    void externalTopologyStored(const MeshPointMembership::Binding& binding) {
        if (topologyAlias(binding)) {
            points.indexStorage();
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

    void adopt(const Prepared& next, const std::function<bool()>& stillCurrent = {}) {
        if (stillCurrent && !stillCurrent()) {
            return;
        }
        if (!gestures.captured() && !completing) {
            ++lifetime->serial;
        }
        const auto admission = source.inspect(next);
        if (!admission) {
            retire();
            return;
        }
        auto* mesh = admission->mesh;
        const bool bindingChanged = admission->bindingChanged;
        const auto ranges = Mesh2DSelection::captureDepthRanges(dimensions, positioner);
        auto staged = view.takePrepared(next.publication.target, mesh, next.publication.snapshot, ranges);
        if (bindingChanged) {
            const auto held = lifetime;
            const auto serial = ++held->serial;
            source.retire();
            gestures.abandonQuiet();
            inputToken = 0;
            source.retireContext();
            if (!held->owner || held->serial != serial || (stillCurrent && !stillCurrent())) {
                return;
            }
            view.clearInteraction();
            topology.retire();
        }
        source.adopt(next, bindingChanged);
        view.setPhaseLimits({ next.publication.frequencyMinimum, next.publication.frequencyMaximum });
        if (!gestures.captured() && !gestures.setSurface(next.publication.group, next.publication.snapshot.wrapsVertices())) {
            retire();
            return;
        }
        const auto update = view.adoptGeometry(next.publication.target, mesh, next.publication.snapshot,
                ranges, linking(), bindingChanged, staged ? &*staged : nullptr);
        const auto structural = topology.takePreparedCompletion({ points.target(), points.mesh() },
                next.publication.snapshot);
        if (structural && structural->relocate) {
            view.relocate(interactionMorph());
        }
        const Continuation continuation(*this);
        if (structural) {
            points.retainFramesForCurrentSelection();
            view.copySelectionCoordinates(true);
            source.prepareContext();
            if (!continuation.valid()) {
                return;
            }
        } else if ((update.retainsCoordinates || gestures.captured()) && (update.geometryChanged || update.selectionChanged)) {
            points.retainFramesForCurrentSelection();
            view.copySelectionCoordinates(true);
        } else if (!update.retainsCoordinates && !gestures.captured()
                && (update.geometryChanged || update.selectionChanged || update.linksChanged)) {
            if (!prepareFrames()) {
                return;
            }
            if (continuation.lifetime->owner == nullptr || continuation.lifetime->serial != continuation.serial) {
                return;
            }
        }
        view.refreshDepth(update.geometryChanged, source.prepared().scratchRevision, staged ? &*staged : nullptr);
        publish(update.geometryChanged);
    }

    Product preparePresentation(const Prepared& next) {
        const auto admission = source.inspect(next);
        if (!admission) {
            view.discardPrepared();
            auto product = view.product();
            product.geometry.reset();
            product.selection.reset();
            product.depthLines.reset();
            product.visible = false;
            product.valid = false;
            return product;
        }
        return view.preparePresentation(next.publication.target, admission->mesh, next.publication.snapshot,
                Mesh2DSelection::captureDepthRanges(dimensions, positioner), admission->bindingChanged,
                next.scratchRevision);
    }

    void refreshFacts() {
        if (!source.isPrepared()) {
            publish();
            return;
        }
        if (!displayBound()) {
            retire();
            return;
        }
        const bool selectionChanged = points.selectionChanged();
        const Continuation continuation(*this);
        if (!gestures.captured() && (selectionChanged || points.linksChanged(linking())) && !prepareFrames()) {
            return;
        }
        if (selectionChanged && !notify(continuation, false)) {
            return;
        }
        view.refreshDepth(false, source.prepared().scratchRevision);
        publish();
    }

    bool hover(const Context& context) {
        view.beginPointer();
        if (!source.isPrepared() || !displayBound() || inputToken != 0 || !validView(context)) {
            return false;
        }
        const bool changed = view.hover(context, interactionMorph());
        publish(true);
        return changed;
    }

    void viewChanged(const Context& context, bool notifying) {
        view.retainView(context);
        if (!bound() || !validView(*view.context())) {
            return;
        }
        view.reprojectView(notifying);
        publish();
    }

    bool selectCached(const Context& context, const Continuation& continuation) {
        MeshClickSelection::Hooks hooks;
        hooks.fallback = [this] { return points.fallback(view.pointerFeedback().world, interactionMorph()); };
        hooks.refreshBounds = [this] { view.refreshBounds(); };
        hooks.prepareSelectedFrames = [this] { points.prepareSelectedFrames(linking(), positioner.getMorphPosition()); };
        hooks.prepareFramesAndNotify = [this, &continuation] {
            return prepareFrames() && notify(continuation, false);
        };
        hooks.updateOpposite = [this] { ++counts.deferredOppositeUpdates; };
        return MeshClickSelection::apply({ library.getSelectedByType(points.target().group), points.current().vertex, true },
                context.pointer.modifiers.isShiftDown(), hooks).has_value();
    }

    bool captureDrag(const Context& context, const Continuation& continuation, bool refreshOnClickRelease = true) {
        return gestures.capturePoint({ points.target(), points.mesh(), source.coordinateTargets(), source.collider() },
                points.current(), source.dragContext(context), source.editSource(),
                [&continuation] { return continuation.valid(); }, refreshOnClickRelease);
    }

    bool captureCreation(const Context& context, const Continuation& continuation) {
        const auto world = view.world();
        const auto prepared = points.snapshot();
        const auto created = topology.create({ points.target(), points.mesh() },
                { { world.x, world.y, 0.f, prepared.intercepts().size(), false },
                  dimensions, prepared, world, interactionMorph(), viewport(context), source.collider() });
        if (!continuation.valid()) {
            return false;
        }
        if (created) {
            points.current().vertex = created->vertex;
            points.current().cube = created->cube;
        } else {
            view.relocate(interactionMorph());
        }
        const auto origin = created ? MeshPointDrag::Origin::Created : MeshPointDrag::Origin::RejectedCreation;
        if (!gestures.capturePoint({ points.target(), points.mesh(), source.coordinateTargets(), source.collider() },
                points.current(), source.dragContext(context), source.editSource(),
                [&continuation] { return continuation.valid(); }, false, origin)) {
            return false;
        }
        if (created && (!gestures.preparePointCreation() || !continuation.valid())) {
            return false;
        }
        gestures.setCurrent(points.current().vertex, points.current().cube);
        if (!created) {
            view.copySelectionCoordinates(true);
        }
        publish(true);
        return continuation.valid();
    }

    bool capturePencil(const Context& context, const Continuation& continuation) {
        const auto action = PencilInteraction::action(context.pointer.leftButtonDown, context.pointer.rightButtonDown,
                settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
        return gestures.capturePencil({ points.target(), points.mesh(), source.coordinateTargets() }, view.world(),
                source.editSource(), [&continuation] { return continuation.valid(); }, action);
    }

    bool replacePencilRange(const MeshPencil::Binding& binding, std::vector<Intercept> fitted,
                           Rasterization::SnapshotView snapshot, const MorphPosition& morph) {
        const Continuation continuation(*this);
        const auto resolve = resolver();
        return topology.replacePencilRange({ binding.target, binding.mesh }, std::move(fitted), std::move(snapshot),
                morph, source.collider(), [&continuation, resolve] { return continuation.valid() && resolve() != nullptr; });
    }

    bool captureCurve(const Continuation& continuation) {
        const auto& current = points.current();
        const auto target = points.captureCoordinateTarget(current.vertex);
        return gestures.captureCurve({ points.target(), points.mesh(), current.interceptIndex, target.resolve },
                current.cube, view.world().y, source.editSource(), [&continuation] { return continuation.valid(); });
    }

    SelectionGesture::Binding groupBinding() {
        const auto resolve = resolver();
        return source.selectionBinding([resolve]() -> std::optional<SelectionGesture::HandleCapture> {
            auto* owner = resolve();
            if (owner == nullptr) {
                return std::nullopt;
            }
            const auto& basis = owner->gestures.groupBasis();
            return owner->source.captureHandle(basis.pivots, basis.cornersStart);
        });
    }

    bool captureAction(PointListInteraction::SelectorAction intent, const Context& context,
                       const Continuation& continuation) {
        using Action = PointListInteraction::SelectorAction;
        const auto current = [&continuation] { return continuation.valid(); };
        switch (intent) {
            case Action::Select:         return captureDrag(context, continuation);
            case Action::Create:         return captureCreation(context, continuation);
            case Action::ClearSelection: return captureDrag(context, continuation, false);
            case Action::Reshape:        return captureCurve(continuation);
            case Action::BoxSelect:      return gestures.captureMarquee(groupBinding(), view.groupContext(context), source.editSource(), current);
            case Action::DragCorner:     return gestures.captureHandle(groupBinding(), view.groupContext(context), view.highlightedEdge(), source.editSource(), current);
            default:                    return false;
        }
    }

    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& accepted) {
        if (!admitted() || inputToken != 0 || history.active() || !validView(context)
                || !editingAvailable(context)) {
            return 0;
        }
        const int tool = settings.getGlobalSettingValue(AppSettings::Tool);
        view.beginPointer();
        view.position(context);
        const auto token = inputToken = ++nextToken;
        completing = false;
        const Continuation continuation(*this);
        publish();
        if (accepted) {
            accepted(token);
        }
        if (!continuation.valid() || !prepareFrames() || !notify(continuation, false)) {
            continuation.abandon();
            return 0;
        }
        if (settings.getGlobalSettingValue(AppSettings::Tool) != tool || !editingAvailable(context)) {
            continuation.abandon();
            return 0;
        }
        const bool painting = tool == Tools::Pencil;
        const auto intent = painting ? PointListInteraction::SelectorAction::Idle : action(context);
        const bool selecting = intent == PointListInteraction::SelectorAction::Select;
        if (selecting && !selectCached(context, continuation)) {
            continuation.abandon();
            return 0;
        }
        if (intent == PointListInteraction::SelectorAction::ClearSelection) {
            gestures.clearSelection();
            points.clearSelectedFrames();
            view.resetBox();
            if (!publishSelected() || !continuation.valid()) {
                continuation.abandon();
                return 0;
            }
        }
        if (!notify(continuation, true)) {
            continuation.abandon();
            return 0;
        }
        points.locate(view.pointerFeedback().world, viewport(context), interactionMorph());
        publish(true);
        const auto callback = completed;
        if (selecting && callback) {
            callback({ points.target(), false, false, true });
        }
        if (!continuation.valid()) {
            continuation.abandon();
            return 0;
        }
        const bool captured = painting ? capturePencil(context, continuation) : captureAction(intent, context, continuation);
        if (!captured) {
            continuation.abandon();
            return 0;
        }
        if (!selecting && callback) {
            callback({ points.target(), false, false, false });
        }
        return continuation.valid() ? token : 0;
    }

    bool movePencil(const Context& context, const Continuation& continuation) {
        MeshPencil::Movement movement;
        {
            const juce::ScopedLock gate(audio.getLock());
            movement = gestures.movePencil(view.world(), source.pencilContext(context));
        }
        if (!movement.valid || !continuation.valid()) {
            return false;
        }
        const bool copyCoordinates = !gestures.pencilCreating();
        if (copyCoordinates) {
            view.copySelectionCoordinates(true);
        }
        publish(copyCoordinates);
        return gestures.refreshMovement(movement) && continuation.valid();
    }

    bool movementFeedback(const Continuation& continuation) {
        view.copySelectionCoordinates(true);
        publish(true);
        return notify(continuation, false);
    }

    std::optional<CurveReshapeGesture::MovingTargets> prepareCurveFrame(
            Vertex* vertex, VertCube* cube, const Continuation& continuation) {
        if (!continuation.valid()) {
            return std::nullopt;
        }
        PointListInteraction::applySelection(library.getSelectedByType(points.target().group),
                { PointListInteraction::SelectionDisposition::Replace, vertex });
        if (!prepareFrames() || !notify(continuation, false)) {
            return std::nullopt;
        }
        view.resetBox();
        const auto morph = interactionMorph();
        const auto frameViewport = viewport(*view.context());
        const auto links = linking();
        const auto resolve = resolver();
        return SpectrumEditGestures::curveTargets(cube, vertex,
                { dimensions, view.world(), morph, frameViewport,
                  [this](int dimension) { return positioner.getValue(dimension); },
                  [links](int dimension) {
                      return dimension == Vertex::Time ? links.time : dimension == Vertex::Red ? links.red : links.blue;
                  } }, links, [resolve](Vertex* target) {
                    auto* owner = resolve();
                    return owner != nullptr ? owner->points.captureCoordinateTarget(target) : VertexCoordinateEdits::Target {};
                });
    }

    bool moveCurve(const Context& context, const Continuation& continuation) {
        const auto movement = gestures.moveCurve(view.world().y, context.zoom.h, points.snapshot(),
                [this, &continuation](Vertex* vertex, VertCube* cube) {
                    return prepareCurveFrame(vertex, cube, continuation);
                });
        if (!movement.valid || !continuation.valid()) {
            return false;
        }
        if (!movement.frameMissing && !movementFeedback(continuation)) {
            return false;
        }
        return gestures.refreshMovement(movement) && continuation.valid();
    }

    bool movePoint(const Context& context, const Continuation& continuation) {
        MeshPointDrag::Movement movement;
        {
            const juce::ScopedLock gate(audio.getLock());
            movement = gestures.movePoint(source.dragContext(context), [this, &continuation] {
                return prepareSelected() && notify(continuation, false);
            });
        }
        if (!movement.valid || !continuation.valid() || !movementFeedback(continuation)) {
            return false;
        }
        return gestures.refreshMovement(movement) && continuation.valid();
    }

    bool moveGroup(const Context& context, const Continuation& continuation) {
        SelectionGesture::Movement movement;
        {
            const juce::ScopedLock gate(audio.getLock());
            movement = gestures.moveGroup(view.groupContext(context));
        }
        if (!movement.valid || !continuation.valid()) {
            return false;
        }
        if (movement.selectionChanged) {
            points.retainFramesForCurrentSelection();
        }
        view.copySelectionCoordinates(true);
        publish(true);
        return gestures.refreshMovement(movement) && continuation.valid();
    }

    bool move(const Context& context, std::uint64_t token) {
        if (token == 0 || token != inputToken || !gestures.captured() || !bound() || !validView(context)) {
            return false;
        }
        const Continuation continuation(*this);
        view.beginPointer();
        view.position(context);
        if (gestures.groupActive()) {
            return moveGroup(context, continuation);
        }
        if (gestures.pencilActive()) {
            return movePencil(context, continuation);
        }
        if (!gestures.creationOrigin()
                && !PointListInteraction::selectionButton(context.pointer.leftButtonDown, context.pointer.rightButtonDown,
                settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1)) {
            return true;
        }
        return gestures.curveActive() ? moveCurve(context, continuation) : movePoint(context, continuation);
    }

    bool finishGesture(bool physical, const std::function<bool()>& physicalUp = {}) {
        if (gestures.pencilActive()) {
            return view.context() && gestures.finishPencil(source.pencilContext(*view.context()), !physical, physicalUp);
        }
        return gestures.finish(physicalUp);
    }

    bool finish(std::uint64_t token, bool physical) {
        if (token == 0 || inputToken != token) {
            return false;
        }
        if (!bound()) {
            gestures.abandonQuiet();
            inputToken = 0;
            completing = false;
            publish();
            return true;
        }
        if (completing) {
            const Continuation continuation(*this);
            const bool finished = finishGesture(false);
            if (!continuation.valid()) {
                return false;
            }
            inputToken = 0;
            completing = false;
            publish(true);
            return finished;
        }
        completing = true;
        const Continuation continuation(*this);
        const bool pointClick = gestures.pointClick();
        const bool physicalGroup = physical && gestures.groupActive();
        if (physicalGroup && !gestures.sealGroup()) {
            continuation.abandon();
            return false;
        }
        if ((pointClick || physicalGroup) && !MeshSelectionRelease::prepare(
                !library.getSelectedByType(points.target().group).empty(), {
            [this, physicalGroup, &continuation] {
                return (physicalGroup ? prepareSelected() : prepareFrames()) && continuation.valid();
            }, [&continuation] {
                return notify(continuation, true);
            }, [this, &continuation] {
                view.refreshBounds();
                return continuation.valid();
            }
        })) {
            continuation.abandon();
            return false;
        }
        const auto physicalUp = physical ? std::function<bool()>([&continuation] {
            if (!continuation.valid()) {
                return false;
            }
            auto* owner = continuation.lifetime->owner;
            owner->source.completeSelectionRelease();
            return continuation.valid();
        }) : std::function<bool()> {};
        if (!finishGesture(physical, physicalUp) || !continuation.valid()) {
            continuation.abandon();
            return false;
        }
        inputToken = 0;
        completing = false;
        publish(true);
        const auto callback = completed;
        if ((pointClick || physicalGroup) && callback) {
            callback({ points.target(), false, false, true });
        }
        return continuation.operation.valid() && continuation.lifetime->owner != nullptr;
    }

    bool completeTopology(const MeshPointMembership::Binding& captured, const Continuation& continuation) {
        completing = true;
        const auto callback = completed;
        const bool prepared = gestures.prepareTargetReplay(captured.target, source.editSource(), [callback](const auto& target) {
            if (callback) {
                callback({ target, false, true, false });
            }
        });
        continuation.endCompletion();
        if (!prepared || !continuation.valid()) {
            return false;
        }
        view.resetBox();
        publish(true);
        return continuation.valid();
    }

    bool canEraseSelected() const {
        return admitted() && !library.getSelectedByType(points.target().group).empty();
    }

    bool eraseSelected() {
        if (!canEraseSelected()) {
            return false;
        }
        const MeshPointMembership::Binding captured { points.target(), points.mesh() };
        const auto held = lifetime;
        const auto operation = history.operation();
        if (inputToken != 0 && !finish(inputToken, false)) {
            return false;
        }
        auto* owner = held->owner;
        if (!operation.valid() || owner == nullptr || owner->inputToken != 0 || !owner->admitted()
                || owner->gestures.captured() || owner->history.active()
                || owner->points.mesh() != captured.mesh || !sameTarget(owner->points.target(), captured.target)) {
            return false;
        }
        const Continuation completion(*owner);
        if (!owner->topology.eraseSelected(captured, owner->source.collider()) || !completion.valid()) {
            return false;
        }
        return owner->completeTopology(captured, completion);
    }

    std::function<Impl*()> resolver() const {
        const auto current = source.captureCurrent();
        const std::weak_ptr<Lifetime> weak = lifetime;
        return [weak, current]() -> Impl* {
            const auto held = weak.lock();
            return held && current() ? held->owner : nullptr;
        };
    }

    MeshLibrary& library;
    Settings& settings;
    MorphPositioner& positioner;
    SessionHistory& history;
    SynthAudioSource& audio;
    PreparedMeshSelection points;
    SpectrumEditGestures gestures;
    SpectrumAuthoredView view;
    SpectrumTopology topology;
    std::function<void(const Change&)> completed;
    TopologyRetiring topologyRetiring;
    std::shared_ptr<Lifetime> lifetime;
    SpectrumEditSource source;
    Counts counts;
    std::uint64_t inputToken {};
    std::uint64_t nextToken {};
    bool completing {};
};

SpectrumPointSelection::SpectrumPointSelection(SingletonRepo& repo, SessionHistory& history,
        std::function<void(const Change&)> completed, std::function<bool()> opposite,
        TopologyRetiring topologyRetiring, BeforeDetaching beforeDetaching) :
        impl (std::make_unique<Impl>(repo, history, std::move(completed), std::move(opposite),
                                   std::move(topologyRetiring), std::move(beforeDetaching))) {
}

SpectrumPointSelection::~SpectrumPointSelection() = default;
void SpectrumPointSelection::adoptPrepared(const Prepared& prepared, const std::function<bool()>& stillCurrent) {
    impl->adopt(prepared, stillCurrent);
}
SpectrumPointSelection::Product SpectrumPointSelection::preparePresentation(const Prepared& prepared) {
    return impl->preparePresentation(prepared);
}
void SpectrumPointSelection::discardPresentation() { impl->view.discardPrepared(); }
bool SpectrumPointSelection::presentationVisible() const { return impl->view.presentationVisible(); }
void SpectrumPointSelection::awaitPrepared() { impl->awaitPrepared(); }
void SpectrumPointSelection::refreshFacts() { impl->refreshFacts(); }
void SpectrumPointSelection::refreshPresentationMetadata() { impl->publish(); }
void SpectrumPointSelection::viewChanged(const Context& context, bool notifying) { impl->viewChanged(context, notifying); }

void SpectrumPointSelection::refreshLinkedSelection() {
    if (!impl->admitted()) {
        return;
    }
    impl->points.retainFramesForCurrentSelection();
    impl->view.copySelectionCoordinates(true);
    impl->publish(true);
}

bool SpectrumPointSelection::retainCoordinatePreparation() {
    return impl->points.retainCoordinatePreparation();
}

bool SpectrumPointSelection::beginExternalTopology(const MeshPointMembership::Binding& binding) {
    return impl->beginExternalTopology(binding);
}

void SpectrumPointSelection::externalTopologyStored(const MeshPointMembership::Binding& binding) {
    impl->externalTopologyStored(binding);
}

void SpectrumPointSelection::retireExternalCubes(const MeshPointMembership::Binding& binding,
                                               const std::vector<VertCube*>& cubes) {
    impl->retireExternalCubes(binding, cubes);
}

VertexCoordinateEdits::Target SpectrumPointSelection::captureCoordinateTarget(Vertex* vertex) const {
    return impl->source.captureCoordinateTarget(vertex);
}

void SpectrumPointSelection::retire() { impl->retire(); }
void SpectrumPointSelection::retire(int group) {
    if (impl->points.target().group == group) {
        impl->retire();
    }
}
SpectrumPointSelection::Product SpectrumPointSelection::product() const { return impl->view.product(); }
PointPointerFeedback SpectrumPointSelection::pointerFeedback() const { return impl->view.pointerFeedback(); }
MeshPointHoverView SpectrumPointSelection::hoverView() const {
    const bool valid = impl->source.isPrepared() && impl->displayBound();
    return { impl->points.target(), impl->points.mesh(),
             valid ? impl->points.cubeIndexOf(impl->points.current().cube) : -1,
             impl->view.world(), valid, valid ? impl->points.current().vertex : nullptr };
}
MeshPointStorageView SpectrumPointSelection::storageView() const {
    if (!impl->points.storageCurrent()) {
        return {};
    }
    return { impl->points.target(), impl->points.mesh(),
             [owner = impl.get()](Vertex* vertex) { return owner->points.indexOf(vertex); },
             [owner = impl.get()](VertCube* cube) { return owner->points.cubeIndexOf(cube); } };
}
bool SpectrumPointSelection::locateLinked(const Vertex2& pointer, const MeshSelectionGeometry::Viewport& view) {
    if (!hoverView().valid || view.normalizationWidth <= 0 || view.normalizationHeight <= 0
            || !ViewportGeometry::isValidZoom(view.zoom)) {
        return false;
    }
    const bool changed = impl->view.locateLinked(pointer, view, impl->interactionMorph());
    impl->publish(true);
    return changed;
}
bool SpectrumPointSelection::hover(const Context& context) { return impl->hover(context); }

void SpectrumPointSelection::leave() {
    impl->view.leave();
    impl->publish(true);
}

std::uint64_t SpectrumPointSelection::press(const Context& context, const std::function<void(std::uint64_t)>& accepted) {
    return impl->press(context, accepted);
}

bool SpectrumPointSelection::release(const Context&, std::uint64_t token) { return impl->finish(token, true); }
bool SpectrumPointSelection::eraseSelected() { return impl->eraseSelected(); }
bool SpectrumPointSelection::move(const Context& context, std::uint64_t token) { return impl->move(context, token); }
bool SpectrumPointSelection::finishInput(std::uint64_t token) {
    if (!ownsInput(token)) {
        return false;
    }
    const auto lifetime = impl->lifetime;
    const auto operation = impl->history.operation();
    const bool finished = impl->finish(token, false);
    if (!lifetime->owner || !operation.valid()) {
        return false;
    }
    lifetime->owner->gestures.flushPending();
    return finished && lifetime->owner != nullptr && operation.valid();
}
void SpectrumPointSelection::flushPending() { impl->gestures.flushPending(); }
bool SpectrumPointSelection::hasPendingUpdates() const { return impl->gestures.pending(); }
SpectrumPointDrag::Frames SpectrumPointSelection::movingFrames() const { return impl->gestures.movingFrames(); }

bool SpectrumPointSelection::prepareReplay() {
    if (impl->gestures.captured()) {
        return false;
    }
    const auto callback = impl->completed;
    const auto unprepared = [callback](const auto& target) {
        if (callback) {
            callback({ target, false, true, false });
        }
    };
    if (const auto replayed = impl->topology.takeReplayedTarget()) {
        // C1's inverse drains Cube before Vertex preparation: locate against
        // retained raw data, with the new storage admission, before rebuilding.
        if (!replayed->forward && !replayed->replacement) {
            impl->view.relocate(impl->interactionMorph());
            if (replayed->removal) {
                impl->points.clearInteraction();
            }
        }
        return impl->gestures.prepareTargetReplay(replayed->binding.target, impl->source.editSource(), unprepared);
    }
    return impl->gestures.prepareReplay(impl->source.editSource(), unprepared);
}
bool SpectrumPointSelection::ownsInput(std::uint64_t token) const { return token != 0 && impl->inputToken == token; }
void SpectrumPointSelection::setScalarObserver(VertexScalarContext::Observer observer) { impl->source.observe(std::move(observer)); }
std::shared_ptr<const VertexScalarContext> SpectrumPointSelection::scalarContext() const { return impl->source.context(); }

void SpectrumPointSelection::guidePublished(const MeshLibrary::LayerTarget& target, bool published, bool global) {
    impl->view.guidePublished(target, published, global);
}

void SpectrumPointSelection::envelopePublished(int group, bool global) {
    impl->view.envelopePublished(group, global);
}

SpectrumPointSelection::Counts SpectrumPointSelection::operationCounts() const {
    auto counts = impl->counts;
    static_cast<PreparedMeshSelection::Counts&>(counts) = impl->points.operationCounts();
    counts.depth = impl->view.depthCounts();
    counts.publications = impl->view.publicationCount();
    counts.drag = impl->gestures.pointCounts();
    counts.reshapeWrites = impl->gestures.reshapeWrites();
    counts.group = impl->gestures.groupCounts();
    counts.groupIndexVisits = impl->gestures.groupIndexVisits();
    counts.pencil = impl->gestures.pencilCounts();
    counts.membership = impl->topology.operationCounts();
    const auto source = impl->source.operationCounts();
    counts.boundPreparations = source.boundPreparations;
    counts.selectionNotifications = source.selectionNotifications;
    counts.focusNotifications = source.focusNotifications;
    counts.physicalReleases = source.graphics.selectionReleases;
    counts.audioEnablementRefreshes = source.graphics.audioEnablementRefreshes;
    return counts;
}

}
