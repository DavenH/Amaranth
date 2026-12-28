#include <utility>

#include <App/Settings.h>
#include <Util/CycleEnums.h>

#include "EnvelopeInput.h"
#include "EnvelopeTopology.h"

namespace CycleQt {

EnvelopeInput::EnvelopeInput(EnvelopeSelectionState& state, EnvelopeTopology& topology) :
        state        (state)
    ,   topology     (topology)
    ,   reshape      (state.history)
    ,   pointDrag    (state.history, state.coordinates, state.settings, state.dimensions, true)
    ,   pencil       (state.history, state.dimensions, [this](const auto& binding, auto fitted, auto prepared, auto morph) {
        return this->topology.replacePencilRange(binding, std::move(fitted), std::move(prepared), std::move(morph));
    })
    ,   pencilSource (state, topology, pencil) {
}

EnvelopeInput::~EnvelopeInput() {
    state.close();
    close();
}

void EnvelopeInput::close() {
    reshape.abandon();
    pointDrag.abandon();
    pencil.abandon();
    state.selection.retire(state.cache.target());
    curveCube = nullptr;
    pressReceipt = {};
    markerReceipt = {};
}

void EnvelopeInput::retire(const EnvelopeSelectionState::Turn& turn) {
    if (turn.current()) {
        close();
    }
}

void EnvelopeInput::awaitPrepared(const EnvelopeSelectionState::Turn& turn) {
    if (!turn.current()) {
        return;
    }
    if (editing()) {
        reshape.abandon();
        pointDrag.abandon();
        pencil.abandon();
        state.selection.retire(state.cache.target());
        pressReceipt = {};
    }
    markerReceipt = {};
}

void EnvelopeInput::retireBinding() {
    const auto turn = state.beginTurn();
    retire(turn);
    state.retireSource(turn);
}

bool EnvelopeInput::editing() const {
    return reshape.active() || pointDrag.active() || state.selection.active() || pencil.active();
}

std::uint64_t EnvelopeInput::pressedToken() const {
    if ((pressReceipt.mode == Mode::Curve && !reshape.active())
            || (pressReceipt.mode == Mode::Point && !pointDrag.active())
            || (pressReceipt.mode == Mode::Pencil && !pencil.active())
            || ((pressReceipt.mode == Mode::Group || pressReceipt.mode == Mode::GroupCompleting)
                    && !state.selection.active())) {
        return 0;
    }
    return pressReceipt.token;
}

bool EnvelopeInput::ownsInput(std::uint64_t token) const { return token != 0 && token == pressedToken(); }
MeshPointDrag::Counts EnvelopeInput::pointCounts() const { return pointDrag.operationCounts(); }
std::size_t EnvelopeInput::curveWrites() const { return reshape.writeCount(); }
MeshPencil::Counts EnvelopeInput::pencilCounts() const { return pencil.operationCounts(); }
std::shared_ptr<const PencilPathPresentation::State> EnvelopeInput::pencilPath() const { return pencil.publication(); }
std::optional<bool> EnvelopeInput::preparePencilReplay() { return pencilSource.prepareReplay(); }

std::uint64_t EnvelopeInput::abortPress(EnvelopeInput* owner, const EnvelopeSelectionState::Turn& turn,
                                      std::uint64_t token) {
    // Destruction closes State before Input fields/children are released. An old
    // turn may clean its own receipt after reentry, never a successor token.
    if (turn.alive() && owner->pressReceipt.token == token) {
        owner->reshape.abandon();
        owner->pointDrag.abandon();
        owner->pencil.abandon();
        owner->state.selection.retire(owner->pressReceipt.target);
        owner->pressReceipt = {};
    }
    return 0;
}

bool EnvelopeInput::hover(const Context& context) {
    const auto turn = state.beginTurn();
    state.view.beginPointer();
    if (!turn.current() || !state.admitted() || pressReceipt.token != 0) {
        return false;
    }
    return state.view.hover(context, state.source.interactionMorph());
}

PointListInteraction::SelectorAction EnvelopeInput::action(const Context& context) const {
    return state.view.action(context, state.settings.getGlobalSettingValue(AppSettings::SelectWithRight) != 0);
}

std::uint64_t EnvelopeInput::press(
        const Context& context, const std::function<void(std::uint64_t)>& onAccepted) {
    const auto operation = state.history.operation();
    const auto turn = state.beginTurn();
    state.view.beginPointer();
    const int tool = state.settings.getGlobalSettingValue(AppSettings::Tool);
    if (!state.admitted() || editing() || (tool != Tools::Selector && tool != Tools::Pencil)) {
        return 0;
    }
    state.view.position(context);
    const bool painting = tool == Tools::Pencil;
    const auto intent = painting ? PointListInteraction::SelectorAction::Idle : action(context);
    if (intent == PointListInteraction::SelectorAction::ClearSelection) {
        clearSelection(true);
        return 0;
    }
    const bool shaping = intent == PointListInteraction::SelectorAction::Reshape;
    const bool grouping = intent == PointListInteraction::SelectorAction::BoxSelect
            || intent == PointListInteraction::SelectorAction::DragCorner;
    const bool creating = intent == PointListInteraction::SelectorAction::Create;
    if (!painting && !shaping && !grouping && !creating && intent != PointListInteraction::SelectorAction::Select) {
        return 0;
    }
    if ((painting || shaping || grouping || creating) && !state.source.publication().envelope) {
        return 0;
    }
    const auto captured = state.cache.target();
    const auto token = ++sequence;
    const auto input = painting ? Mode::Pencil : grouping ? Mode::Group : shaping ? Mode::Curve
            : state.source.publication().envelope ? Mode::Point : Mode::Selection;
    pressReceipt = { token, captured, state.cache.mesh(), state.selectionRevision, input };
    if (onAccepted) {
        onAccepted(token);
        if (!turn.current() || !state.admitted() || pressReceipt.token != token) {
            return abortPress(this, turn, token);
        }
    }
    std::shared_ptr<const VertexScalarContext> contextPublication;
    std::optional<EnvelopeTopology::Creation> creation;
    bool changed {};
    {
        const juce::ScopedLock gate(state.audio);
        if (!state.source.selectedAdmitted()) {
            pressReceipt = {};
            return 0;
        }
        if (painting) {
            state.prepareFrames();
            const auto stroke = PencilInteraction::action(context.pointer.leftButtonDown,
                    context.pointer.rightButtonDown,
                    state.settings.getGlobalSettingValue(AppSettings::SelectWithRight) != 0);
            if (!pencilSource.begin(context, stroke, turn)) {
                return abortPress(this, turn, token);
            }
        } else if (creating) {
            state.prepareFrames();
            creation = topology.create(context, turn);
            if (!creation || !pointDrag.begin(state.source.dragBinding(), creation->vertex, creation->cube,
                    state.source.dragContext(context, state.view.pointer().world), creation->origin)) {
                return abortPress(this, turn, token);
            }
            state.prepareFrames();
        } else if (grouping) {
            state.prepareFrames();
            const auto groupContext = state.view.selectionContext(context);
            const bool began = intent == PointListInteraction::SelectorAction::BoxSelect
                    ? state.selection.beginMarquee(state.source.selectionBinding(), groupContext)
                    : state.selection.beginHandle(state.source.selectionBinding(), groupContext,
                            state.view.highlightedEdge());
            if (!began) {
                return abortPress(this, turn, token);
            }
        } else if (!shaping) {
            auto* fallback = state.cache.current().vertex;
            if (fallback == nullptr) {
                fallback = state.cache.fallback(state.view.pointer().world, state.source.interactionMorph());
            }
            auto& logical = state.library.getSelectedByType(state.cache.target().group);
            const bool shift = context.pointer.modifiers.isShiftDown();
            const auto edit = PointListInteraction::selection(logical, state.cache.current().vertex, fallback, shift);
            const auto cached = state.cache.current();
            if (shift && edit.disposition == PointListInteraction::SelectionDisposition::Add) {
                state.cache.current().vertex = edit.vertex;
            }
            if (input == Mode::Point && !pointDrag.begin(state.source.dragBinding(), state.cache.current().vertex,
                    state.cache.current().cube, state.source.dragContext(context, state.view.pointer().world))) {
                state.cache.current() = cached;
                return abortPress(this, turn, token);
            }
            changed = PointListInteraction::applySelection(logical, edit);
            state.prepareFrames();
            if (shift) {
                state.view.refreshBox();
            }
        } else {
            state.prepareFrames();
        }
        contextPublication = state.source.captureContext();
    }
    if (painting || grouping || creating) {
        if (!state.publishContext(std::move(contextPublication), false, turn) || !operation.valid()) {
            return abortPress(this, turn, token);
        }
        state.source.notify(true);
        if (!turn.current() || !operation.valid() || !state.admitted() || pressReceipt.token != token) {
            return abortPress(this, turn, token);
        }
    } else if (!state.publishContext(std::move(contextPublication), true, turn)) {
        return abortPress(this, turn, token);
    }
    if (creation) {
        const juce::ScopedLock gate(state.audio);
        if (!topology.completeCreation(*creation, turn)
                || !state.publishContext(state.source.captureContext(), false, turn)
                || !operation.valid()) {
            return abortPress(this, turn, token);
        }
    }
    {
        const juce::ScopedLock gate(state.audio);
        state.view.locate(context, state.source.interactionMorph());
        if (input == Mode::Point) {
            pointDrag.setCurrent(state.cache.current().vertex, state.cache.current().cube);
        }
        if (shaping) {
            auto* vertex = state.cache.current().vertex;
            curveCube = state.cache.current().cube;
            if (vertex == nullptr || !state.source.cubeAdmitted(captured, state.cache.mesh(), curveCube)
                    || !reshape.begin({ captured, state.cache.mesh(), state.cache.current().interceptIndex,
                                        state.source.vertexResolver(captured, state.cache.mesh(), vertex) }, state.view.pointer().world.y)) {
                return abortPress(this, turn, token);
            }
        }
    }
    const auto callback = state.completed;
    if (callback) {
        const bool inserted = creation && creation->origin == MeshPointDrag::Origin::Created;
        callback({ captured, inserted, inserted, changed, false });
    }
    return turn.current() ? token : abortPress(this, turn, token);
}

bool EnvelopeInput::drag(const Context& context, std::uint64_t token) {
    if (token == 0 || token != pressReceipt.token || pressReceipt.mode == Mode::GroupCompleting) {
        return false;
    }
    if (pressReceipt.mode == Mode::Group) {
        return dragGroup(context, token);
    }
    if (pressReceipt.mode == Mode::Pencil) {
        const auto turn = state.beginTurn();
        state.view.beginPointer();
        return pencilSource.drag(context, { pressReceipt.target, pressReceipt.mesh }, turn);
    }
    return pressReceipt.mode == Mode::Point ? dragPoint(context, token) : dragCurve(context, token);
}

bool EnvelopeInput::dragGroup(const Context& context, std::uint64_t token) {
    const auto operation = state.history.operation();
    const auto turn = state.beginTurn();
    state.view.beginPointer();
    if (!state.selection.active() || !state.admitted()) {
        return false;
    }
    const auto captured = *state.selection.target();
    state.view.position(context);
    SelectionGesture::Movement movement;
    PointListInteraction::Effects phase;
    bool prepared {};
    {
        const juce::ScopedLock gate(state.audio);
        if (state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid() || !state.admitted() || pressReceipt.token != token) {
            return false;
        }
        movement = state.selection.update(state.view.selectionContext(context));
        if (!movement.valid) {
            retireBinding();
            return false;
        }
        const bool boxing = state.selection.boxing();
        if (boxing) {
            state.cache.retainFramesForCurrentSelection();
        }
        state.copySelection();
        if (boxing) {
            // Original marquee changes selection paint without notifying the
            // inspector or scheduling source preparation during movement.
            return true;
        }
        VertexValueBatch completion;
        state.source.completeValue(captured.target, captured.mesh, &completion);
        if (!completion.writes.empty() && !state.selection.adoptApplied(completion)) {
            retireBinding();
            return false;
        }
        phase = state.source.effects(PointListInteraction::Phase::Movement,
                movement.prepareLocal, movement.firstMove, movement.loweredDetail);
        prepared = state.applyPhase(captured.target, captured.mesh, phase);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback({ captured.target, prepared, phase.globalRefresh, false, false });
    }
    return turn.current() && operation.valid();
}

bool EnvelopeInput::dragCurve(const Context& context, std::uint64_t token) {
    const auto operation = state.history.operation();
    const auto turn = state.beginTurn();
    state.view.beginPointer();
    if (token == 0 || token != pressReceipt.token || pressReceipt.mode != Mode::Curve || !reshape.active() || !state.admitted()) {
        return false;
    }
    state.view.position(context);
    const auto captured = *reshape.target();
    CurveReshapeGesture::Movement movement;
    PointListInteraction::Effects phase;
    bool prepared {};
    bool synchronized {};
    {
        const juce::ScopedLock gate(state.audio);
        if (state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid() || !state.admitted()) {
            return false;
        }
        const auto moving = state.source.reshapeTargets(captured, curveCube, context, state.view.pointer().world);
        if (!moving) {
            retireBinding();
            return false;
        }
        movement = reshape.update(state.view.pointer().world.y, context.zoom.h, state.cache.snapshot(), *moving);
        if (!movement.valid) {
            retireBinding();
            return false;
        }
        if (!movement.frameMissing) {
            PointListInteraction::applySelection(state.library.getSelectedByType(captured.binding.group),
                    { PointListInteraction::SelectionDisposition::Replace, movement.vertex });
            state.prepareFrames();
            state.view.resetBox();
            // C1's semantic selection feedback precedes implicit marker writes.
            if (!state.publishContext(state.source.captureContext(), false, turn) || !operation.valid()) {
                return false;
            }
        }
        const auto synced = state.source.completeValue(captured.binding, captured.mesh);
        synchronized = synced.scalarChanged;
        if (synchronized) {
            state.history.markModified();
        }
        phase = state.source.effects(PointListInteraction::Phase::Movement,
                movement.changed, movement.firstMove, !movement.frameMissing);
        prepared = state.applyPhase(captured.binding, captured.mesh, phase);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback({ captured.binding, prepared, phase.globalRefresh, !movement.frameMissing,
                   movement.changed || synchronized });
    }
    return turn.current() && operation.valid();
}

bool EnvelopeInput::dragPoint(const Context& context, std::uint64_t token) {
    const auto operation = state.history.operation();
    const auto turn = state.beginTurn();
    state.view.beginPointer();
    if (!pointDrag.active() || !state.admitted()) {
        return false;
    }
    const auto captured = *pointDrag.target();
    state.view.position(context);
    const auto writes = pointDrag.operationCounts().edits.writes;
    MeshPointDrag::Movement movement;
    PointListInteraction::Effects phase;
    bool prepared {};
    {
        const juce::ScopedLock gate(state.audio);
        if (state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid() || !state.admitted() || pressReceipt.token != token) {
            return false;
        }
        movement = pointDrag.update(state.source.dragContext(context, state.view.pointer().world), [&] {
            state.prepareFrames();
            return state.publishContext(state.source.captureContext(), false, turn) && operation.valid()
                    && pressReceipt.token == token && pointDrag.active();
        });
        if (!turn.current() || !operation.valid() || pressReceipt.token != token) {
            return false;
        }
        if (!movement.valid) {
            retireBinding();
            return false;
        }
        state.copySelection();
        if (!state.publishContext(state.source.captureContext(), false, turn) || !operation.valid()) {
            return false;
        }
        VertexValueBatch completion;
        state.source.completeValue(captured.target, captured.mesh, &completion);
        if (!completion.writes.empty() && !pointDrag.adoptApplied(completion)) {
            retireBinding();
            return false;
        }
        phase = state.source.effects(PointListInteraction::Phase::Movement,
                movement.prepareLocal, movement.firstMove, movement.loweredDetail);
        prepared = state.applyPhase(captured.target, captured.mesh, phase);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const bool persisted = pointDrag.operationCounts().edits.writes != writes;
    const auto callback = state.completed;
    if (callback) {
        callback({ captured.target, prepared, phase.globalRefresh, true, persisted });
    }
    return turn.current() && operation.valid();
}

bool EnvelopeInput::finishPoint(bool physicalRelease) {
    const auto operation = state.history.operation();
    const auto turn = state.beginTurn();
    const auto receipt = std::exchange(pressReceipt, {});
    if (receipt.mode != Mode::Point || !pointDrag.active() || !state.source.checked(receipt.target, receipt.mesh)) {
        pointDrag.abandon();
        return false;
    }
    EnvelopeSelectionChange completion;
    {
        const juce::ScopedLock gate(state.audio);
        if (!state.admitted() || !state.source.selectedAdmitted()) {
            pointDrag.abandon();
            return false;
        }
        if (state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid() || !state.admitted()) {
            return false;
        }
        const auto result = pointDrag.finish();
        if (!result || !result->accepted || !turn.current() || !operation.valid()) {
            return false;
        }
        if (physicalRelease && result->clickOnly) {
            const auto context = state.clickReleaseContext();
            if (context && (!state.publishContext(context, true, turn) || !operation.valid())) {
                return false;
            }
        }
        // Point history commits before Envelope's physical marker-up phase.
        completion = state.completeCoordinateRelease(receipt.target, receipt.mesh,
                { result->prepareLocal, result->releaseIntent, result->loweredDetail, result->recorded },
                physicalRelease);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback(completion);
    }
    return turn.current() && operation.valid();
}

bool EnvelopeInput::finishReshape(bool physicalRelease) {
    const auto operation = state.history.operation();
    const auto turn = state.beginTurn();
    const auto receipt = std::exchange(pressReceipt, {});
    if (receipt.mode != Mode::Curve || !reshape.active() || !state.source.checked(receipt.target, receipt.mesh)) {
        reshape.abandon();
        return false;
    }
    EnvelopeEditSource::Completion markers;
    std::optional<CurveReshapeGesture::Completion> result;
    PointListInteraction::Effects phase;
    bool prepared {};
    {
        const juce::ScopedLock gate(state.audio);
        if (!state.admitted() || !state.source.selectedAdmitted()) {
            reshape.abandon();
            return false;
        }
        if (state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid()) {
            return false;
        }
        if (physicalRelease) {
            markers = state.source.finishMarkers(receipt.target, receipt.mesh);
        }
        result = reshape.finish();
        if (!result) {
            return false;
        }
        phase = state.source.effects(PointListInteraction::Phase::Release, result->changed, false, result->loweredDetail);
        prepared = markers.prepared;
        prepared |= state.applyPhase(receipt.target, receipt.mesh, phase);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback({ receipt.target, prepared, phase.globalRefresh, false, result->changed });
    }
    return turn.current() && operation.valid();
}

bool EnvelopeInput::finishGroup(bool physicalRelease) {
    const auto operation = state.history.operation();
    const auto turn = state.beginTurn();
    const auto receipt = pressReceipt;
    const bool completingContext = receipt.mode == Mode::GroupCompleting;
    if ((receipt.mode != Mode::Group && !completingContext) || !state.selection.active()
            || !state.source.checked(receipt.target, receipt.mesh)) {
        state.selection.retire(receipt.target);
        pressReceipt = {};
        return false;
    }
    EnvelopeSelectionChange completion;
    {
        const juce::ScopedLock gate(state.audio);
        if (!state.admitted() || !state.source.selectedAdmitted()) {
            state.selection.retire(receipt.target);
            pressReceipt = {};
            return false;
        }
        if (state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid() || !state.admitted()) {
            return false;
        }
        if (!completingContext) {
            // A quiet finish requested by a prepared/focus observer consumes
            // this phase instead of publishing the same context recursively.
            pressReceipt.mode = Mode::GroupCompleting;
            if (!state.library.getSelectedByType(receipt.target.group).empty()) {
                state.prepareFrames();
                const auto context = state.source.captureContext();
                if (physicalRelease) {
                    if (!state.publishContext(context, true, turn) || !operation.valid()) {
                        return false;
                    }
                } else {
                    state.source.prepareContext(context);
                    if (!turn.current() || !operation.valid()) {
                        return false;
                    }
                }
                // Original group-up focus observes the retained pre-up corners.
                state.view.refreshBox();
            }
        }
        // Group release completes frames/focus before committing coordinates.
        pressReceipt = {};
        const auto result = state.selection.finish(false);
        if (!result || !result->accepted || !turn.current() || !operation.valid()) {
            return false;
        }
        completion = state.completeCoordinateRelease(receipt.target, receipt.mesh,
                { result->prepareLocal, result->releaseIntent, result->loweredDetail, result->recorded },
                physicalRelease);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback(completion);
    }
    return turn.current() && operation.valid();
}

bool EnvelopeInput::finishPencil(bool physicalRelease) {
    const auto turn = state.beginTurn();
    const auto receipt = std::exchange(pressReceipt, {});
    const auto context = state.view.context();
    return receipt.mode == Mode::Pencil && context
            && pencilSource.finish(*context, { receipt.target, receipt.mesh }, physicalRelease, turn);
}

bool EnvelopeInput::release(const Context& context, std::uint64_t token) {
    if (token == 0 || token != pressReceipt.token || pressReceipt.mode == Mode::GroupCompleting) {
        return false;
    }
    if (pressReceipt.mode == Mode::Curve) {
        return finishReshape(true);
    }
    if (pressReceipt.mode == Mode::Point) {
        state.view.retainInput(context);
        return finishPoint(true);
    }
    if (pressReceipt.mode == Mode::Group) {
        state.view.retainInput(context);
        return finishGroup(true);
    }
    if (pressReceipt.mode == Mode::Pencil) {
        state.view.retainInput(context);
        return finishPencil(true);
    }
    const auto receipt = std::exchange(pressReceipt, {});
    const auto turn = state.beginTurn();
    if (!state.admitted() || !EnvelopeSelectionState::sameTarget(state.cache.target(), receipt.target) || state.cache.mesh() != receipt.mesh) {
        return false;
    }
    std::shared_ptr<const VertexScalarContext> contextPublication;
    {
        const juce::ScopedLock gate(state.audio);
        if (!state.source.selectedAdmitted()) {
            return false;
        }
        state.view.retainInput(context);
        contextPublication = state.clickReleaseContext();
    }
    if (contextPublication) {
        if (!state.publishContext(std::move(contextPublication), true, turn)) {
            return false;
        }
    }
    return finishMarkers(receipt.target, turn);
}

bool EnvelopeInput::finishMarkers(const MeshLibrary::LayerTarget& target,
        const EnvelopeSelectionState::Turn& turn) {
    const auto completion = state.finishMarkers(target, turn);
    if (!completion) {
        return false;
    }
    if (completion->prepared) {
        markerReceipt = {};
    }
    const auto callback = state.completed;
    if (callback) {
        callback(*completion);
    }
    return turn.current();
}

bool EnvelopeInput::toggleMarker(std::uint64_t token, Marker marker) {
    if (token == 0 || markerReceipt.token != token) {
        return false;
    }
    const auto receipt = std::exchange(markerReceipt, {});
    const auto turn = state.beginTurn();
    if (!state.admitted() || !EnvelopeSelectionState::sameTarget(state.cache.target(), receipt.target) || state.cache.mesh() != receipt.mesh
            || receipt.selectionRevision != state.selectionRevision) {
        return false;
    }
    return state.toggleMarker(receipt.target, receipt.mesh, marker, turn);
}

bool EnvelopeInput::deselectAll() { return clearSelection(false); }

bool EnvelopeInput::clearSelection(bool resetHover) {
    const auto turn = state.beginTurn();
    if (!state.admitted()) {
        return false;
    }
    {
        const juce::ScopedLock gate(state.audio);
        state.selection.deselectAll();
        state.prepareFrames();
        if (resetHover) {
            state.view.resetBox();
        } else {
            state.view.refreshBox();
        }
    }
    const auto captured = state.cache.target();
    if (!state.publishContext(state.source.captureContext(), false, turn)) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback({ captured, false, false, true, false });
    }
    return true;
}

void EnvelopeInput::leave() {
    state.beginTurn();
    state.view.leave();
}

bool EnvelopeInput::finishInput() {
    if (pressReceipt.mode == Mode::Pencil) {
        return finishPencil(false);
    }
    if (pressReceipt.mode == Mode::Curve) {
        return finishReshape(false);
    }
    if (pressReceipt.mode == Mode::Point) {
        return finishPoint(false);
    }
    if (pressReceipt.mode == Mode::Group || pressReceipt.mode == Mode::GroupCompleting) {
        return finishGroup(false);
    }
    return cancelPress(pressReceipt.token);
}

bool EnvelopeInput::eraseSelected() {
    const auto operation = state.history.operation();
    const MeshPointMembership::Binding binding { state.cache.target(), state.cache.mesh() };
    if (pressedToken() != 0 && !finishInput()) {
        return false;
    }
    if (!operation.valid() || pressedToken() != 0) {
        return false;
    }
    markerReceipt = {};
    return topology.eraseSelected(binding, state.currentTurn());
}

bool EnvelopeInput::cancelPress(std::uint64_t token) {
    if (token == 0 || token != pressReceipt.token) {
        return false;
    }
    if (pressReceipt.mode == Mode::Pencil) {
        return finishPencil(false);
    }
    if (pressReceipt.mode == Mode::Curve) {
        return finishReshape(false);
    }
    if (pressReceipt.mode == Mode::Point) {
        return finishPoint(false);
    }
    if (pressReceipt.mode == Mode::Group || pressReceipt.mode == Mode::GroupCompleting) {
        return finishGroup(false);
    }
    pressReceipt = {};
    return true;
}

std::optional<MeshLibrary::LayerTarget> EnvelopeInput::captureViewTarget(const Context& context) {
    const auto turn = state.beginTurn();
    state.view.beginPointer();
    if (!isViewTargetCurrent(state.cache.target())) {
        return {};
    }
    state.view.position(context);
    if (action(context) != PointListInteraction::SelectorAction::MiddleZoom) {
        return {};
    }
    const auto captured = state.cache.target();
    std::shared_ptr<const VertexScalarContext> contextPublication;
    {
        const juce::ScopedLock gate(state.audio);
        if (!state.source.selectedAdmitted()) {
            return {};
        }
        state.prepareFrames();
        contextPublication = state.source.captureContext();
    }
    if (!state.publishContext(std::move(contextPublication), true, turn) || !isViewTargetCurrent(captured)) {
        return {};
    }
    {
        const juce::ScopedLock gate(state.audio);
        state.view.locate(context, state.source.interactionMorph());
    }
    return captured;
}

bool EnvelopeInput::isViewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return EnvelopeSelectionState::sameTarget(target, state.cache.target()) && state.admitted() && pressReceipt.token == 0
            && state.settings.getGlobalSettingValue(AppSettings::Tool) == Tools::Selector;
}

bool EnvelopeInput::viewPointer(const Context& context, const MeshLibrary::LayerTarget& target) {
    const auto turn = state.beginTurn();
    state.view.beginPointer();
    if (!turn.current() || !isViewTargetCurrent(target)) {
        return false;
    }
    state.view.position(context);
    return true;
}

bool EnvelopeInput::completeViewRelease() {
    const auto turn = state.beginTurn();
    const auto captured = state.cache.target();
    if (!isViewTargetCurrent(captured)) {
        return false;
    }
    {
        const juce::ScopedLock gate(state.audio);
        if (!state.source.selectedAdmitted()) {
            return false;
        }
    }
    return finishMarkers(captured, turn);
}

std::uint64_t EnvelopeInput::captureMarker() {
    if (!state.admitted()) {
        return 0;
    }
    const auto token = ++sequence;
    markerReceipt = { token, state.cache.target(), state.cache.mesh(), state.selectionRevision };
    return token;
}

}
