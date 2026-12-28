#include <utility>

#include "EnvelopePointSelection.h"
#include "EnvelopeInput.h"
#include "EnvelopeSelectionState.h"
#include "EnvelopeTopology.h"

namespace CycleQt {

class EnvelopePointSelection::Impl final {
public:
    Impl(SingletonRepo& repo, SessionHistory& history, std::function<void(const Change&)> completed,
         std::function<bool(const MeshLibrary::LayerTarget&)> accepted,
         MeshPointMembership::Before beforeMutation, MeshPointMembership::BeforeDetaching beforeDetaching) :
            state    (repo, history, std::move(completed), std::move(accepted))
        ,   topology (state, std::move(beforeMutation), std::move(beforeDetaching))
        ,   input    (state, topology) {
        const auto lifetime = state.currentTurn();
        state.setEraseCommand({ [this, lifetime] {
            return lifetime.alive() && topology.canEraseSelected();
        }, [this, lifetime] {
            return lifetime.alive() && input.eraseSelected();
        } });
    }

    ~Impl() {
        state.close();
        input.close();
        state.shutdown();
    }

    bool beginExternalTopology(const MeshPointMembership::Binding& binding) {
        if (state.topologyAlias(binding) && input.editing()) {
            return false;
        }
        return state.beginExternalTopology(binding);
    }

    void retire() {
        const auto turn = state.beginTurn();
        input.retire(turn);
        state.retireSource(turn);
    }

    void awaitPrepared() {
        const auto turn = state.beginTurn();
        input.awaitPrepared(turn);
        state.awaitPrepared();
    }

    void refreshFacts(bool geometryCurrent) {
        const auto turn = state.currentTurn();
        if (state.refreshFacts(geometryCurrent) == EnvelopeSelectionState::FactsUpdate::RetireSource && turn.current()) {
            retire();
        }
    }

    void refreshPrepared(const EnvelopeGraphicSource::Publication& publication, const std::function<bool()>& current) {
        auto update = state.beginPreparedUpdate(publication);
        const auto turn = update.continuation;
        if (update.retiresInput()) {
            input.retire(turn);
        }
        if (current && !current()) {
            return;
        }
        if (state.applyPreparedUpdate(update, current) && turn.current()) {
            retire();
        }
    }

    EnvelopeSelectionState state;
    EnvelopeTopology topology;
    EnvelopeInput input;
};

EnvelopePointSelection::EnvelopePointSelection(SingletonRepo& repo, SessionHistory& history,
        std::function<void(const Change&)> completed,
        std::function<bool(const MeshLibrary::LayerTarget&)> accepted,
        MeshPointMembership::Before beforeMutation, MeshPointMembership::BeforeDetaching beforeDetaching) :
        impl(std::make_unique<Impl>(repo, history, std::move(completed), std::move(accepted),
                                   std::move(beforeMutation), std::move(beforeDetaching))) {
}

EnvelopePointSelection::~EnvelopePointSelection() = default;
std::optional<EnvelopePointSelection::Product> EnvelopePointSelection::prepareDecoration(
        const EnvelopeGraphicSource::Publication& publication) {
    auto result = impl->state.prepareDecoration(publication);
    if (result) {
        result->pressedToken = impl->input.pressedToken();
        result->editing = impl->input.editing();
        result->pencilPath = impl->input.pencilPath();
    }
    return result;
}

void EnvelopePointSelection::discardDecoration() { impl->state.discardDecoration(); }
void EnvelopePointSelection::refreshPrepared(const EnvelopeGraphicSource::Publication& publication,
                                            const std::function<bool()>& current) {
    impl->refreshPrepared(publication, current);
}
void EnvelopePointSelection::refreshFacts(bool geometryCurrent) { impl->refreshFacts(geometryCurrent); }
bool EnvelopePointSelection::presentationVisible() const { return impl->state.presentationVisible(); }
void EnvelopePointSelection::awaitPrepared() { impl->awaitPrepared(); }
void EnvelopePointSelection::retire() { impl->retire(); }
bool EnvelopePointSelection::beginExternalTopology(const MeshPointMembership::Binding& binding) {
    return impl->beginExternalTopology(binding);
}

void EnvelopePointSelection::externalTopologyStored(const MeshPointMembership::Binding& binding) {
    impl->state.externalTopologyStored(binding);
}

void EnvelopePointSelection::retireExternalCubes(const MeshPointMembership::Binding& binding,
        const std::vector<VertCube*>& cubes) const {
    impl->state.retireExternalCubes(binding, cubes);
}

bool EnvelopePointSelection::editing() const { return impl->input.editing(); }
bool EnvelopePointSelection::prepareReplay() {
    if (const auto replayed = impl->topology.prepareReplay()) {
        return *replayed;
    }
    if (const auto replayed = impl->input.preparePencilReplay()) {
        return *replayed;
    }
    return impl->state.prepareReplay();
}
bool EnvelopePointSelection::ownsInput(std::uint64_t token) const { return impl->input.ownsInput(token); }

EnvelopePointSelection::Product EnvelopePointSelection::product() const {
    auto result = impl->state.product();
    result.pressedToken = impl->input.pressedToken();
    result.editing = impl->input.editing();
    result.pencilPath = impl->input.pencilPath();
    return result;
}

EnvelopePointSelection::Counts EnvelopePointSelection::operationCounts() const {
    auto result = impl->state.operationCounts();
    result.reshapeWrites = impl->input.curveWrites();
    result.pointDrag = impl->input.pointCounts();
    result.membership = impl->topology.operationCounts();
    result.pencil = impl->input.pencilCounts();
    return result;
}

PointPointerFeedback EnvelopePointSelection::pointerFeedback() const { return impl->state.pointerFeedback(); }

juce::String EnvelopePointSelection::pointerCoordinates(const PointPointerFeedback& pointer) const {
    return impl->state.pointerCoordinates(pointer);
}

bool EnvelopePointSelection::hover(const Context& context) { return impl->input.hover(context); }
void EnvelopePointSelection::leave() { impl->input.leave(); }

std::uint64_t EnvelopePointSelection::press(const Context& context,
        const std::function<void(std::uint64_t)>& accepted) {
    return impl->input.press(context, accepted);
}

bool EnvelopePointSelection::drag(const Context& context, std::uint64_t token) { return impl->input.drag(context, token); }
bool EnvelopePointSelection::release(const Context& context, std::uint64_t token) { return impl->input.release(context, token); }
bool EnvelopePointSelection::finishInput() { return impl->input.finishInput(); }
bool EnvelopePointSelection::eraseSelected() { return impl->input.eraseSelected(); }
bool EnvelopePointSelection::cancelPress(std::uint64_t token) { return impl->input.cancelPress(token); }

std::optional<MeshLibrary::LayerTarget> EnvelopePointSelection::captureViewTarget(const Context& context) {
    return impl->input.captureViewTarget(context);
}

bool EnvelopePointSelection::isViewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return impl->input.isViewTargetCurrent(target);
}

bool EnvelopePointSelection::viewPointer(const Context& context, const MeshLibrary::LayerTarget& target) {
    return impl->input.viewPointer(context, target);
}

void EnvelopePointSelection::directViewChanged(const Context& context) { impl->state.directViewChanged(context); }
void EnvelopePointSelection::notifyingViewChanged(const Context& context) { impl->state.notifyingViewChanged(context); }
bool EnvelopePointSelection::completeViewRelease() { return impl->input.completeViewRelease(); }
void EnvelopePointSelection::synchronizeImplicitValue() { impl->state.synchronizeImplicitValue(); }

bool EnvelopePointSelection::deselectAll() { return impl->input.deselectAll(); }
std::uint64_t EnvelopePointSelection::captureMarker() { return impl->input.captureMarker(); }
bool EnvelopePointSelection::toggleMarker(std::uint64_t token, Marker marker) { return impl->input.toggleMarker(token, marker); }

void EnvelopePointSelection::setScalarObserver(VertexScalarContext::Observer observer) {
    impl->state.setScalarObserver(std::move(observer));
}

std::shared_ptr<const VertexScalarContext> EnvelopePointSelection::scalarContext() const {
    return impl->state.scalarContext();
}

}
