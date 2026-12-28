#include <array>
#include <optional>
#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Inter/MeshSelectionRelease.h>
#include <Inter/MorphPositioner.h>
#include <Util/CycleEnums.h>

#include "FlatPointEditor.h"
#include "FlatPointState.h"
#include "CurveReshapeGesture.h"
#include "PointListMembership.h"
#include "PointListPencil.h"
#include "SurfacePointDrag.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

}

class FlatPointEditor::Impl {
public:
    struct Lifetime {
        Impl* owner {};
        std::uint64_t serial {};
    };

    struct Receipt {
        explicit Receipt(Impl& owner) :
                lifetime  (owner.lifetime)
            ,   serial    (lifetime->serial)
            ,   token     (owner.token)
            ,   operation (owner.history.operation()) {
        }
        [[nodiscard]] bool alive() const {
            const auto* owner = lifetime->owner;
            return operation.valid() && owner != nullptr && lifetime->serial == serial
                    && owner->token == token;
        }
        [[nodiscard]] bool valid() const {
            return alive() && lifetime->owner->bound();
        }
        [[nodiscard]] std::uint64_t reject() const {
            auto* owner = lifetime->owner;
            if (owner != nullptr && lifetime->serial == serial && owner->token == token) {
                owner->token = 0;
                owner->abandonCaptures();
                owner->completing = false;
                owner->view.metadata(owner->publication());
            }
            return 0;
        }
        std::shared_ptr<Lifetime> lifetime;
        std::uint64_t serial;
        std::uint64_t token;
        SessionHistory::Operation operation;
    };

    Impl(SingletonRepo& repo, SessionHistory& history, Spec spec, FlatPointSource source) :
            library    (repo.get<MeshLibrary>("MeshLibrary"))
        ,   settings   (repo.get<Settings>("Settings"))
        ,   positioner (repo.getMorphPosition())
        ,   audio      (repo.get<SynthAudioSource>("SynthAudioSource").getLock())
        ,   history    (history)
        ,   edits      (history)
        ,   group      (spec.group)
        ,   effects    (history, settings)
        ,   point      (history, settings, edits, effects)
        ,   reshape    (history)
        ,   membership (repo, history, group, [this](const auto& binding, auto kind, bool forward, bool interactive) {
            return beforeMembership(binding, kind, forward, interactive);
        })
        ,   pencil     (history, edits, membership)
        ,   state      (repo, history, edits, spec, std::move(source))
        ,   points     (state.cache())
        ,   selection  (state.selectionGesture())
        ,   view       (state.authoredView())
        ,   dimensions (state.pointDimensions()) {
        lifetime->owner = this;
        refresh();
    }

    ~Impl() {
        lifetime->owner = nullptr;
        state.invalidateBinding();
        abandonCaptures();
        state.retireContext();
    }

    void abandonStrokes() {
        point.abandon();
        reshape.abandon();
        pencil.abandon();
    }

    void abandonCaptures() {
        abandonStrokes();
        selection.retire(points.target());
    }

    bool bound() const { return state.bound(); }

    FlatPointAuthoredView::Publication publication() const {
        return { bound(), token, settings.getGlobalSettingValue(AppSettings::Tool), pencil.publication() };
    }

    SurfaceEditEffects::Source editSource(
            FlatPointSource::PreparationPurpose purpose = FlatPointSource::PreparationPurpose::Live) const {
        auto captured = state.captureEffects(purpose);
        captured.local = [held = lifetime, current = captured.current] {
            auto* owner = held->owner;
            return owner != nullptr && current && current() && owner->adopt();
        };
        return captured;
    }

    bool prepareScalar(const Receipt& receipt) {
        if (!receipt.valid()) {
            return false;
        }
        state.prepareScalar(editSource(FlatPointSource::PreparationPurpose::AuthoredEdit));
        return receipt.valid();
    }

    bool adopt(const Receipt& receipt, bool bindingChanged = false) {
        if (state.adoptGeometry(publication(), bindingChanged)) {
            return prepareScalar(receipt);
        }
        return receipt.valid();
    }

    bool adopt(bool bindingChanged = false) {
        const Receipt receipt(*this);
        if (!receipt.alive()) {
            static_cast<void>(receipt.reject());
            return false;
        }
        return adopt(receipt, bindingChanged);
    }

    bool suspendPreviewInput() {
        state.invalidateBinding();
        ++lifetime->serial;
        token = 0;
        completing = false;
        const Receipt retired(*this);
        if (!retired.alive()) {
            return false;
        }
        if (point.captured() && library.isLayerTarget(points.target())) {
            point.finish();
        }
        if (!retired.alive()) {
            return false;
        }
        if (pencil.active() && library.isLayerTarget(points.target())) {
            pencil.finish(true, {}, &audio);
        }
        if (!retired.alive()) {
            return false;
        }
        abandonStrokes();
        if (selection.active()) {
            selection.retire(points.target());
        }
        state.retireContextQuiet();
        return retired.alive();
    }

    void refresh() {
        const Receipt entry(*this);
        if (!entry.alive()) {
            static_cast<void>(entry.reject());
            return;
        }
        const auto update = state.bindingUpdate();
        if (update.preview) {
            if (!view.previewing() && !suspendPreviewInput()) {
                return;
            }
            state.preparePreview(update, publication());
            return;
        }
        if (update.bindingChanged) {
            state.invalidateBinding();
            ++lifetime->serial;
            token = 0;
            completing = false;
            const Receipt retired(*this);
            if (!retired.alive()) {
                return;
            }
            if (point.captured() && library.isLayerTarget(points.target())) {
                point.finish();
            }
            if (!retired.alive()) {
                return;
            }
            if (pencil.active() && library.isLayerTarget(points.target())) {
                pencil.finish(true, {}, &audio);
            }
            if (!retired.alive()) {
                return;
            }
            abandonCaptures();
            state.retireContextQuiet();
            state.bind(update);
        }
        if (update.mesh != nullptr) {
            adopt(update.bindingChanged);
        } else {
            view.publishSelection(publication(), false);
        }
    }

    bool meshChangeCurrent(std::uint64_t ticket) const {
        return ticket != 0 && lifetime->serial == ticket && token == 0;
    }

    std::uint64_t beginMeshChange(bool retainVertices) {
        if (completing || token != 0 || point.captured() || reshape.active() || pencil.active() || selection.active()) {
            return 0;
        }
        const Receipt before(*this);
        if (!before.alive()) {
            return 0;
        }
        const auto ticket = ++lifetime->serial;
        completing = true;
        state.invalidateBinding();
        abandonStrokes();
        state.retireContextQuiet();
        if (!retainVertices) {
            state.clearInteraction();
        }
        return ticket;
    }

    bool meshWritten(std::uint64_t ticket, const MeshLibrary::LayerTarget& target, const Mesh& mesh) {
        if (!meshChangeCurrent(ticket)) {
            return false;
        }
        const Receipt receipt(*this);
        if (!receipt.alive() || target.group != group || !library.isCurrentLayerTarget(target)) {
            return false;
        }
        auto* current = library.getCurrentMesh(group);
        if (current != &mesh || library.getEffectiveMesh(group) != current) {
            return false;
        }
        points.bind(target, current);
        return true;
    }

    bool notifyMeshSelection(std::uint64_t ticket) {
        if (!meshChangeCurrent(ticket)) {
            return false;
        }
        const Receipt receipt(*this);
        return receipt.alive() && prepareFrames(receipt) && notify(receipt, false);
    }

    bool finishMeshChange(std::uint64_t ticket) {
        if (!meshChangeCurrent(ticket)) {
            return false;
        }
        const Receipt receipt(*this);
        if (!receipt.valid() || !adopt(receipt)) {
            return false;
        }
        if (!state.context() && !prepareScalar(receipt)) {
            return false;
        }
        if (!receipt.alive()) {
            return false;
        }
        completing = false;
        view.metadata(publication());
        return true;
    }

    bool finishMeshBinding(std::uint64_t ticket) {
        if (!meshChangeCurrent(ticket)) {
            return false;
        }
        const Receipt receipt(*this);
        if (!receipt.valid()) {
            return false;
        }
        completing = false;
        view.metadata(publication());
        return true;
    }

    bool abortMeshChange(std::uint64_t ticket) {
        if (!meshChangeCurrent(ticket)) {
            return false;
        }
        completing = false;
        return true;
    }

    bool selectedFrames(const Receipt& receipt) {
        state.prepareSelectedFrames(publication());
        return prepareScalar(receipt);
    }

    bool prepareFrames(const Receipt& receipt) {
        state.prepareFrames(publication());
        return prepareScalar(receipt);
    }

    bool beforeMembership(const PointListMembership::Binding& binding, PointListMutation::Kind kind,
                          bool forward, bool interactive) {
        if (!sameTarget(binding.target, points.target()) || binding.mesh != points.mesh()) {
            return true;
        }
        // An already-completed drag hands its effects to the structural write.
        // Replay can instead retire a still-held click without notifying input.
        const bool ownReplacement = interactive && forward && kind == PointListMutation::Kind::ReplaceRange
                && pencil.committingMembership();
        if (point.captured() || reshape.active() || selection.active() || (pencil.active() && !ownReplacement)) {
            token = 0;
            ++lifetime->serial;
            abandonCaptures();
            completing = false;
        }
        state.retireContextQuiet();
        if (PointListInteraction::resetsSelectionBeforeMembership(kind, forward)) {
            state.clearInteraction();
        }
        return true;
    }

    bool canEraseSelected() const {
        return bound() && !library.getSelectedByType(group).empty();
    }

    bool eraseSelected() {
        if (!canEraseSelected()) {
            return false;
        }
        if (pencil.active()) {
            const Receipt before(*this);
            if (!before.alive()) {
                static_cast<void>(before.reject());
                return false;
            }
            if (!finish(false, false) || !before.operation.valid()
                    || before.lifetime->owner != this) {
                return false;
            }
        }
        const PointListMembership::Binding binding { points.target(), points.mesh() };
        const bool held = point.captured();
        const bool curving = reshape.active();
        const bool grouping = selection.active();
        token = 0;
        completing = false;
        ++lifetime->serial;
        const Receipt receipt(*this);
        if (!receipt.valid()) {
            return false;
        }
        const auto commit = [&] {
            if (!receipt.valid() || !membership.eraseSelected(binding) || !receipt.valid()) {
                return false;
            }
            points.indexStorage();
            return true;
        };
        bool accepted {};
        if (held) {
            accepted = point.finishMembership(commit);
        } else if (grouping) {
            const auto event = effects.beginEvent();
            if (!event.valid() || !receipt.valid() || !selection.seal()) {
                return false;
            }
            const auto completed = selection.finish(false, {}, false);
            accepted = completed && receipt.valid() && effects.finish(
                    { completed->accepted, true, true,
                      SurfaceEditEffects::ReleaseState { true, completed->loweredDetail } }, event, commit);
        } else if (curving) {
            const auto event = effects.beginEvent();
            if (!event.valid() || !receipt.valid()) {
                return false;
            }
            const auto completed = reshape.finish();
            accepted = completed && receipt.valid() && effects.finish(
                    { true, true, true, SurfaceEditEffects::ReleaseState { true, completed->loweredDetail } },
                    event, commit);
        } else {
            if (!effects.capture(editSource()) || !receipt.valid()) {
                return false;
            }
            const auto event = effects.beginEvent();
            accepted = event.valid() && commit() && effects.prepareCaptured({ true, false }, event);
        }
        if (receipt.valid()) {
            view.publishSelection(publication(), true);
        }
        return accepted && receipt.valid();
    }

    bool notify(const Receipt& receipt, bool focus) {
        if (!receipt.valid()) {
            return false;
        }
        if (focus) {
            ++counts.focusNotifications;
        } else {
            ++counts.selectionNotifications;
        }
        state.notify(focus);
        return receipt.valid();
    }

    std::uint64_t clearCached(const Context& context, const Receipt& receipt) {
        state.clearClickSelection(publication());
        if (!prepareScalar(receipt) || !notify(receipt, true)) {
            return receipt.reject();
        }
        view.locate(context, positioner.getMorphPosition());
        token = 0;
        ++lifetime->serial;
        view.publishSelection(publication(), false);
        return 0;
    }

    bool selectCached(const Context& context, const Receipt& receipt) {
        return state.select(context, [this, &receipt] { return prepareFrames(receipt) && notify(receipt, false); })
                && receipt.valid();
    }

    bool captureAction(PointListInteraction::SelectorAction action, const Context& context, const Receipt& receipt) {
        using Action = PointListInteraction::SelectorAction;
        if (action == Action::Reshape || action == Action::BoxSelect || action == Action::DragCorner) {
            if (!effects.capture(editSource()) || !receipt.valid()) {
                return false;
            }
            if (action == Action::Reshape) {
                return true;
            }
            auto binding = state.selectionBinding();
            return action == Action::BoxSelect ? selection.beginMarquee(std::move(binding), view.groupContext(context))
                    : selection.beginHandle(std::move(binding), view.groupContext(context), view.highlightedEdge());
        }
        return point.capture({ points.target(), points.mesh(),
                [this](Vertex* vertex) { return points.captureCoordinateTarget(vertex); }, state.collisionDetector() },
                points.current().vertex, points.current().cube, dimensions, state.movingPacks(),
                state.dragContext(context, view.pointer().world), editSource(), [&receipt] { return receipt.valid(); },
                action == Action::Create ? MeshPointDrag::Origin::Created : MeshPointDrag::Origin::Selection);
    }

    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& accepted) {
        view.beginPointer();
        const int tool = settings.getGlobalSettingValue(AppSettings::Tool);
        if (!bound() || token != 0 || completing || (tool != Tools::Selector && tool != Tools::Pencil)) {
            return 0;
        }
        view.position(context);
        const auto action = view.action(context, settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
        const bool pencilling = tool == Tools::Pencil;
        const auto pencilAction = PencilInteraction::action(context.pointer.leftButtonDown,
                context.pointer.rightButtonDown, settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
        const bool creating = action == PointListInteraction::SelectorAction::Create;
        const bool curving = action == PointListInteraction::SelectorAction::Reshape;
        const bool grouping = action == PointListInteraction::SelectorAction::BoxSelect
                || action == PointListInteraction::SelectorAction::DragCorner;
        const bool clearing = action == PointListInteraction::SelectorAction::ClearSelection;
        if (pencilling ? pencilAction == PencilInteraction::Action::Idle
                : !FlatPointAuthoredView::supportsAction(action)) {
            view.metadata(publication());
            return 0;
        }
        token = ++nextToken;
        ++lifetime->serial;
        const Receipt receipt(*this);
        if (!receipt.valid()) {
            return receipt.reject();
        }
        if ((pencilling || !clearing) && accepted) {
            accepted(token);
        }
        if (!receipt.valid() || !prepareFrames(receipt) || !notify(receipt, false)) {
            return receipt.reject();
        }
        if (pencilling) {
            if (!effects.capture(editSource()) || !receipt.valid()
                    || !pencil.begin({ points.target(), points.mesh(), [this](int, Vertex* vertex) {
                        return points.captureCoordinateTarget(vertex);
                    } }, pencilAction, view.pointer().world)
                    || !receipt.valid() || !notify(receipt, true)) {
                return receipt.reject();
            }
            view.locate(context, positioner.getMorphPosition());
            view.publishSelection(publication(), true);
            return token;
        }
        if (clearing) {
            return clearCached(context, receipt);
        }
        if (creating) {
            const auto world = view.pointer().world;
            const auto created = membership.append({ points.target(), points.mesh() }, world.x, world.y);
            if (!receipt.valid() || !created) {
                return receipt.reject();
            }
            points.indexStorage();
            points.current() = { created->vertex, nullptr };
            if (!prepareFrames(receipt)) {
                return receipt.reject();
            }
        } else if (!curving && !grouping && !selectCached(context, receipt)) {
            return receipt.reject();
        }
        const bool captured = captureAction(action, context, receipt);
        if (!captured || !receipt.valid() || !notify(receipt, true)) {
            return receipt.reject();
        }
        if (creating) {
            const auto event = effects.beginEvent();
            if (!effects.prepareCaptured({ true, false }, event) || !receipt.valid()) {
                return receipt.reject();
            }
        }
        view.locate(context, positioner.getMorphPosition());
        if (curving) {
            const auto target = points.captureCoordinateTarget(points.current().vertex);
            if (!reshape.begin({ points.target(), points.mesh(), points.current().interceptIndex, target.resolve },
                    view.pointer().world.y) || !receipt.valid()) {
                return receipt.reject();
            }
        } else if (!grouping) {
            point.setCurrent(points.current().vertex, points.current().cube);
        }
        view.publishSelection(publication(), true);
        return token;
    }

    std::optional<CurveReshapeGesture::MovingTargets> prepareCurveFrame(Vertex* vertex, const Receipt& receipt) {
        if (!receipt.valid()) {
            return std::nullopt;
        }
        PointListInteraction::applySelection(library.getSelectedByType(group),
                { PointListInteraction::SelectionDisposition::Replace, vertex });
        if (!prepareFrames(receipt) || !notify(receipt, false)) {
            return std::nullopt;
        }
        view.resetBox();
        return CurveReshapeGesture::MovingTargets {
            MeshSelectionGeometry::linkedTargets(nullptr, vertex, dimensions, {}), 1.f, {}
        };
    }

    bool dragCurve(const Context& context, const Receipt& receipt) {
        const auto movement = reshape.update(view.pointer().world.y, context.zoom.h, points.snapshot(),
                [this, &receipt](Vertex* vertex) { return prepareCurveFrame(vertex, receipt); }, &audio);
        if (!movement.valid || !receipt.valid()) {
            static_cast<void>(receipt.reject());
            return false;
        }
        if (movement.frameMissing) {
            view.metadata(publication());
            return true;
        }
        view.publishSelection(publication(), true);
        if (!notify(receipt, false)) {
            return false;
        }
        const auto event = effects.beginEvent();
        if (!event.valid() || !receipt.valid()) {
            return false;
        }
        return effects.refreshMovement({ true, movement.changed, movement.firstMove, movement.loweredDetail }, event)
                && receipt.valid();
    }

    bool drag(const Context& context) {
        view.beginPointer();
        if (!bound() || token == 0 || completing
                || (!point.captured() && !reshape.active() && !selection.active() && !pencil.active())) {
            return false;
        }
        view.position(context);
        const Receipt receipt(*this);
        if (!receipt.valid()) {
            static_cast<void>(receipt.reject());
            return false;
        }
        if (pencil.active()) {
            PointListPencil::Movement movement;
            {
                const juce::ScopedLock lock(audio);
                movement = pencil.update(view.pointer().world);
            }
            if (!movement.valid || !receipt.valid()) {
                static_cast<void>(receipt.reject());
                return false;
            }
            view.publishSelection(publication(), true);
            const auto event = effects.beginEvent();
            if (!event.valid() || !receipt.valid()
                    || !effects.refreshMovement({ true, movement.prepareLocal, movement.firstMove, false }, event)
                    || !receipt.valid()) {
                static_cast<void>(receipt.reject());
                return false;
            }
            return true;
        }
        if (reshape.active()) {
            return dragCurve(context, receipt);
        }
        if (selection.active()) {
            SelectionGesture::Movement movement;
            {
                const juce::ScopedLock lock(audio);
                movement = selection.update(view.groupContext(context));
            }
            if (!movement.valid || !receipt.valid()) {
                static_cast<void>(receipt.reject());
                return false;
            }
            points.retainFramesForCurrentSelection();
            view.publishSelection(publication(), true);
            if (!prepareScalar(receipt)) {
                return false;
            }
            const auto event = effects.beginEvent();
            return effects.refreshMovement({ true, movement.prepareLocal, movement.firstMove,
                                             movement.loweredDetail }, event) && receipt.valid();
        }
        MeshPointDrag::Movement movement;
        {
            const juce::ScopedLock lock(audio);
            movement = point.move(state.dragContext(context, view.pointer().world), [&] {
                return selectedFrames(receipt) && notify(receipt, false);
            });
        }
        if (!movement.valid) {
            static_cast<void>(receipt.reject());
            return false;
        }
        if (!receipt.valid()) {
            return false;
        }
        view.publishSelection(publication(), true);
        return receipt.valid() && notify(receipt, false) && point.refreshMovement(movement) && receipt.valid();
    }

    bool finishPencil(bool physical, const Receipt& receipt) {
        completing = true;
        const auto event = effects.beginEvent();
        if (!event.valid() || !receipt.valid()) {
            static_cast<void>(receipt.reject());
            return false;
        }
        const auto completed = pencil.finish(!physical, [this, &receipt, &event](const auto&, Vertex* last) {
            if (!receipt.valid()) {
                return false;
            }
            points.indexStorage();
            if (!effects.prepareCaptured({ true, false }, event) || !prepareFrames(receipt) || !notify(receipt, false)) {
                return false;
            }
            if (points.indexOf(last) < 0) {
                return false;
            }
            points.current().vertex = last;
            return true;
        }, &audio);
        if (!completed || !receipt.valid()) {
            static_cast<void>(receipt.reject());
            return false;
        }
        token = 0;
        ++lifetime->serial;
        const Receipt after(*this);
        if (!after.valid()) {
            static_cast<void>(after.reject());
            return false;
        }
        const bool accepted = effects.finish({ completed->accepted, true, completed->recorded,
                SurfaceEditEffects::ReleaseState { completed->releaseIntent, false } }, event);
        if (!after.valid()) {
            static_cast<void>(after.reject());
            return false;
        }
        completing = false;
        view.publishSelection(publication(), true);
        return accepted && after.valid();
    }

    bool finish(bool flush = false, bool physical = true) {
        if (completing) {
            return false;
        }
        if (token == 0) {
            if (flush) {
                effects.flushPending();
            }
            return true;
        }
        const Receipt before(*this);
        if (!before.alive()) {
            static_cast<void>(before.reject());
            return false;
        }
        if (pencil.active()) {
            const bool accepted = finishPencil(physical, before);
            if (accepted && flush && before.lifetime->owner == this) {
                effects.flushPending();
            }
            return accepted;
        }
        const bool curving = reshape.active();
        const bool grouping = selection.active();
        if (!point.captured() && !curving && !grouping) {
            token = 0;
            ++lifetime->serial;
            view.metadata(publication());
            return true;
        }
        if (grouping) {
            if (!selection.seal()) {
                static_cast<void>(before.reject());
                return false;
            }
            completing = true;
        }
        const bool prepareRelease = grouping ? physical
                : !curving && !point.moved() && !point.creationOrigin();
        if (prepareRelease
                && !MeshSelectionRelease::prepare(!library.getSelectedByType(group).empty(), {
                [&] { return selectedFrames(before); }, [&] { return notify(before, true); },
                [&] { view.refreshBox(); return before.valid(); } })) {
            static_cast<void>(before.reject());
            return false;
        }
        token = 0;
        ++lifetime->serial;
        const Receipt receipt(*this);
        if (!receipt.alive()) {
            static_cast<void>(receipt.reject());
            return false;
        }
        bool accepted {};
        if (grouping) {
            const auto event = effects.beginEvent();
            if (!event.valid() || !receipt.alive()) {
                static_cast<void>(receipt.reject());
                return false;
            }
            const auto completed = selection.finish(false, {}, false);
            accepted = completed && receipt.valid() && effects.finish(
                    { completed->accepted, true, completed->recorded }, event);
        } else if (curving) {
            const auto event = effects.beginEvent();
            if (!event.valid() || !receipt.alive()) {
                static_cast<void>(receipt.reject());
                return false;
            }
            const auto completed = reshape.finish();
            accepted = completed && receipt.valid() && effects.finish({ true, true, false }, event);
        } else {
            accepted = point.finish();
        }
        if (!receipt.valid()) {
            static_cast<void>(receipt.reject());
            return false;
        }
        completing = false;
        if (flush && receipt.valid()) {
            effects.flushPending();
        }
        if (receipt.valid()) {
            view.publishSelection(publication(), false);
        }
        return accepted && receipt.valid();
    }

    void retire() {
        ++lifetime->serial;
        state.invalidateBinding();
        token = 0;
        completing = false;
        abandonCaptures();
        state.retireContextQuiet();
        state.clearBinding();
        view.publishSelection(publication(), false);
    }

    MeshLibrary& library;
    Settings& settings;
    MorphPositioner& positioner;
    juce::CriticalSection& audio;
    SessionHistory& history;
    VertexCoordinateEdits edits;
    const int group;
    SurfaceEditEffects effects;
    SurfacePointDrag point;
    CurveReshapeGesture reshape;
    PointListMembership membership;
    PointListPencil pencil;
    FlatPointState state;
    PreparedMeshSelection& points;
    SelectionGesture& selection;
    FlatPointAuthoredView& view;
    const Dimensions& dimensions;
    std::shared_ptr<Lifetime> lifetime { std::make_shared<Lifetime>() };
    std::uint64_t token {};
    std::uint64_t nextToken {};
    bool completing {};
    Counts counts;
};

FlatPointEditor::FlatPointEditor(SingletonRepo& repo, SessionHistory& history, Spec spec, FlatPointSource source) :
        impl(std::make_unique<Impl>(repo, history, spec, std::move(source))) {
    impl->state.setEraseCommand({ [this] { return canEraseSelected(); }, [this] { return eraseSelected(); } });
}
FlatPointEditor::~FlatPointEditor() = default;
int FlatPointEditor::group() const { return impl->group; }
void FlatPointEditor::refresh() { impl->refresh(); }
void FlatPointEditor::refreshPresentationMetadata() { impl->view.metadata(impl->publication()); }
std::optional<FlatPointEditor::PreparedInstallation> FlatPointEditor::prepareInstallation(
        const MeshLibrary::LayerTarget& target, const Rasterization::SnapshotView& raw) {
    const Impl::Receipt receipt(*impl);
    if (!receipt.alive()) {
        return std::nullopt;
    }
    return impl->state.prepareInstallation(target, raw, impl->publication(),
            impl->editSource(FlatPointSource::PreparationPurpose::AuthoredEdit));
}
bool FlatPointEditor::notifyInstallation(const PreparedInstallation& installation) {
    const auto current = installation.current;
    const auto scalar = installation.scalar;
    if (!current || !current()) {
        return false;
    }
    const bool notified = !scalar || VertexScalarContextPublisher::notifyPrepared(*scalar);
    return notified && current();
}
FlatPointEditor::Product FlatPointEditor::product() const { return impl->view.product(); }
PointPointerFeedback FlatPointEditor::pointerFeedback() const { return impl->view.pointer(); }
double FlatPointEditor::pointerPadding() const { return impl->state.specification().pointerPadding; }
FlatPointEditor::Frames FlatPointEditor::movingFrames() const {
    return impl->state.movingFrames();
}
FlatPointEditor::Counts FlatPointEditor::operationCounts() const {
    auto result = impl->counts;
    const auto selection = impl->points.operationCounts();
    const auto state = impl->state.operationCounts();
    result.framePreparations = state.framePreparations;
    result.rawPreparations = state.rawPreparations;
    result.detailDispatches = state.detailDispatches;
    result.globalRefreshes = state.globalRefreshes;
    result.geometryCopies = selection.geometryCopies;
    result.copiedPoints = selection.copiedPoints;
    result.selectionCopies = selection.selectionCopies;
    result.hitSearches = selection.hitSearches;
    result.indexVisits = selection.indexVisits;
    result.drag = impl->point.operationCounts();
    result.reshapeWrites = impl->reshape.writeCount();
    result.coordinateWrites = impl->edits.operationCounts().writes;
    const auto pencil = impl->pencil.operationCounts();
    result.pathCopies = pencil.pathCopies;
    result.copiedPathPoints = pencil.copiedPathPoints;
    result.pencilFits = pencil.fits;
    result.pencilPointVisits = pencil.pointVisits;
    result.selectedFrameCopies = selection.selectedFrameCopies;
    result.marqueeQueries = selection.marqueeQueries;
    result.groupIndexVisits = impl->selection.indexVisits();
    result.group = impl->selection.operationCounts();
    return result;
}
bool FlatPointEditor::hover(const Context& context) {
    return impl->view.hover(context, impl->positioner.getMorphPosition(), impl->publication());
}
void FlatPointEditor::leave() {
    impl->view.leave(impl->publication());
}
std::uint64_t FlatPointEditor::press(const Context& context, const std::function<void(std::uint64_t)>& accepted) {
    return impl->press(context, accepted);
}
bool FlatPointEditor::drag(const Context& context) { return impl->drag(context); }
bool FlatPointEditor::release(const Context&) { return impl->finish(); }
bool FlatPointEditor::finishInput() { return impl->finish(true, false); }
bool FlatPointEditor::finishOwnedInput(std::uint64_t token) {
    if ((token != 0 && !ownsInput(token)) || (token == 0 && impl->token != 0)) {
        return false;
    }
    return impl->finish(true, false);
}
std::uint64_t FlatPointEditor::beginMeshChange(bool retainVertices) {
    return impl->beginMeshChange(retainVertices);
}
bool FlatPointEditor::meshWritten(std::uint64_t ticket, const MeshLibrary::LayerTarget& target,
                                      const Mesh& mesh) {
    return impl->meshWritten(ticket, target, mesh);
}
bool FlatPointEditor::notifyMeshSelection(std::uint64_t ticket) { return impl->notifyMeshSelection(ticket); }
bool FlatPointEditor::finishMeshChange(std::uint64_t ticket) { return impl->finishMeshChange(ticket); }
bool FlatPointEditor::finishMeshBinding(std::uint64_t ticket) { return impl->finishMeshBinding(ticket); }
bool FlatPointEditor::abortMeshChange(std::uint64_t ticket) { return impl->abortMeshChange(ticket); }
bool FlatPointEditor::canEraseSelected() const { return impl->canEraseSelected(); }
bool FlatPointEditor::eraseSelected() { return impl->eraseSelected(); }
void FlatPointEditor::retire() { impl->retire(); }
bool FlatPointEditor::ownsInput(std::uint64_t token) const {
    return token != 0 && impl->token == token && impl->bound();
}
bool FlatPointEditor::prepareReplay() {
    const auto held = impl->lifetime;
    const auto membership = impl->membership.takeReplayedTarget();
    const auto coordinate = impl->edits.takeReplayedTarget();
    const auto unprepared = [held](const auto& target) {
        if (auto* owner = held->owner) {
            owner->state.publishUnprepared(target);
        }
    };
    if (membership) {
        const bool current = impl->bound() && sameTarget(membership->target, impl->points.target())
                && membership->mesh == impl->points.mesh();
        if (current) {
            impl->points.indexStorage();
        }
        const Impl::Receipt receipt(*impl);
        if (!receipt.alive()) {
            return false;
        }
        const bool prepared = impl->effects.prepareTargetReplay(membership->target,
                impl->editSource(FlatPointSource::PreparationPurpose::AuthoredEdit), unprepared);
        return prepared && (!current || (receipt.valid() && receipt.lifetime->owner->prepareFrames(receipt)
                && receipt.lifetime->owner->notify(receipt, false)));
    }
    return impl->effects.prepareReplay(coordinate,
            impl->editSource(FlatPointSource::PreparationPurpose::AuthoredEdit), unprepared);
}
void FlatPointEditor::flushPending() { impl->effects.flushPending(); }
bool FlatPointEditor::hasPendingUpdates() const { return impl->effects.pending(); }
void FlatPointEditor::setScalarObserver(VertexScalarContext::Observer observer) {
    impl->state.observe(std::move(observer));
}
VertexScalarContext::Context FlatPointEditor::scalarContext() const { return impl->state.context(); }
void FlatPointEditor::directViewChanged(const Context& context) {
    impl->view.directViewChanged(context, impl->publication());
}
void FlatPointEditor::notifyingViewChanged(const Context& context) {
    impl->view.notifyingViewChanged(context, impl->publication());
}

}
