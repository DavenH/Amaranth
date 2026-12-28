#include <algorithm>
#include <utility>
#include <vector>

#include "JuceHeader.h"
#include "PresetSessionPublication.h"

namespace CycleQt {

struct PresetSession::Subscription::State {
    Listener* listener {};
};

PresetSession::Subscription::Subscription(std::shared_ptr<State> state) : state(std::move(state)) {
}

PresetSession::Subscription::~Subscription() {
    state->listener = nullptr;
}

struct PresetSessionPublication::State {
    template<typename Callback>
    bool deliver(PresetSession::Subscription::State& slot, Callback&& callback) {
        if (slot.listener != nullptr) {
            callback(*slot.listener);
        }
        return active;
    }

    bool notify(PresetSession::Subscription::State& slot, unsigned changes,
                const std::vector<PresetSession::SourceLayerRefresh>& refreshes,
                const std::string& message, unsigned surfaceRepaints, bool envelopeSurfaceChanged,
                bool inspectorChanged, bool displayChanged,
                bool stageChanged, bool reductionChanged, bool morphGestureChanged, bool morphControlChanged);

    std::vector<std::weak_ptr<PresetSession::Subscription::State>> listeners;
    std::vector<PresetSession::SourceLayerRefresh> refreshes;
    std::string error;
    unsigned pending {};
    unsigned mutations {};
    unsigned surfaceRepaints {};
    bool envelopeSurfaceChanged {};
    bool inspectorChanged {};
    bool displayChanged {};
    bool stageChanged {};
    bool reductionChanged {};
    bool morphGestureChanged {};
    bool morphControlChanged {};
    bool loading {};
    bool delivering {};
    bool active { true };
};

bool PresetSessionPublication::State::notify(PresetSession::Subscription::State& slot, unsigned changes,
                                           const std::vector<PresetSession::SourceLayerRefresh>& refreshes,
                                           const std::string& message, unsigned surfaceRepaints,
                                           bool envelopeSurfaceChanged, bool inspectorChanged,
                                           bool displayChanged, bool stageChanged, bool reductionChanged,
                                           bool morphGestureChanged, bool morphControlChanged) {
    if ((changes != 0 || !refreshes.empty())
            && !deliver(slot, [&](auto& listener) { listener.sessionChanged(changes); })) {
        return false;
    }
    for (const auto& refresh : refreshes) {
        if (!deliver(slot, [&](auto& listener) { listener.sourceLayerRefresh(refresh); })) {
            return false;
        }
    }
    if ((changes & PresetSession::ErrorReported) != 0
            && !deliver(slot, [&](auto& listener) { listener.errorReported(message); })) {
        return false;
    }
    if (surfaceRepaints != 0
            && !deliver(slot, [&](auto& listener) { listener.surfaceAuthoringChanged(surfaceRepaints); })) {
        return false;
    }
    if (envelopeSurfaceChanged && !deliver(slot, [](auto& listener) { listener.envelopeSurfaceChanged(); })) {
        return false;
    }
    if (inspectorChanged && !deliver(slot, [](auto& listener) { listener.vertexInspectorChanged(); })) {
        return false;
    }
    if (displayChanged && !deliver(slot, [](auto& listener) { listener.vertexDisplayChanged(); })) {
        return false;
    }
    if (stageChanged && !deliver(slot, [](auto& listener) { listener.processingStageChanged(); })) {
        return false;
    }
    if (reductionChanged && !deliver(slot, [](auto& listener) { listener.detailReductionChanged(); })) {
        return false;
    }
    if (morphGestureChanged && !deliver(slot, [](auto& listener) { listener.morphGestureChanged(); })) {
        return false;
    }
    if (morphControlChanged && !deliver(slot, [](auto& listener) { listener.morphControlChanged(); })) {
        return false;
    }
    return true;
}

PresetSessionPublication::PresetSessionPublication() : state(std::make_shared<State>()) {
}

PresetSessionPublication::~PresetSessionPublication() {
    retire();
}

PresetSessionPublication::Scope::Scope(PresetSessionPublication& publication) : Scope(publication.state) {
}

PresetSessionPublication::Scope::Scope(std::shared_ptr<State> shared) : state(std::move(shared)) {
    ++state->mutations;
}

PresetSessionPublication::Scope::~Scope() {
    if (state->active) {
        --state->mutations;
        drain(state);
    }
}

std::function<std::shared_ptr<void>()> PresetSessionPublication::historyScopeFactory() const {
    return [shared = state] {
        return std::make_shared<Scope>(shared);
    };
}

std::unique_ptr<PresetSession::Subscription> PresetSessionPublication::subscribe(PresetSession::Listener& listener) {
    auto& listeners = state->listeners;
    listeners.erase(std::remove_if(listeners.begin(), listeners.end(),
            [](const auto& entry) { return entry.expired(); }), listeners.end());
    auto slot = std::make_shared<PresetSession::Subscription::State>();
    slot->listener = &listener;
    listeners.emplace_back(slot);
    return std::unique_ptr<PresetSession::Subscription>(new PresetSession::Subscription(std::move(slot)));
}

void PresetSessionPublication::changed(unsigned flags) {
    state->pending |= flags;
    drain(state);
}

void PresetSessionPublication::queueSourceRefresh(PresetSession::SourceLayerRefresh refresh) {
    state->refreshes.push_back(std::move(refresh));
}

void PresetSessionPublication::vertexChanged(const MeshLibrary::LayerTarget& target, bool prepared,
        bool globalRefresh, PresetSession::SourceLayerRefresh::Graphics route,
        const std::shared_ptr<const void>& preparedProduct) {
    if (prepared || globalRefresh) {
        PresetSession::SourceLayerRefresh refresh { target, false };
        refresh.bindingPrepared = prepared;
        refresh.preparedProduct = preparedProduct;
        refresh.graphics = globalRefresh ? route : PresetSession::SourceLayerRefresh::Graphics::None;
        queueSourceRefresh(refresh);
    }
    changed(PresetSession::EditStateChanged);
}

void PresetSessionPublication::surfaceAuthoringChanged(unsigned repaints) {
    const auto lifetime = state;
    lifetime->surfaceRepaints |= repaints;
    drain(lifetime);
}

void PresetSessionPublication::envelopeSurfaceChanged() {
    const auto lifetime = state;
    lifetime->envelopeSurfaceChanged = true;
    drain(lifetime);
}

void PresetSessionPublication::vertexInspectorChanged() {
    const auto lifetime = state;
    lifetime->inspectorChanged = true;
    drain(lifetime);
}

void PresetSessionPublication::vertexDisplayChanged() {
    const auto lifetime = state;
    lifetime->displayChanged = true;
    drain(lifetime);
}

void PresetSessionPublication::processingStageChanged() {
    const auto lifetime = state;
    lifetime->stageChanged = true;
    drain(lifetime);
}

void PresetSessionPublication::detailReductionChanged() {
    const auto lifetime = state;
    lifetime->reductionChanged = true;
    drain(lifetime);
}

void PresetSessionPublication::morphGestureChanged() {
    const auto lifetime = state;
    lifetime->morphGestureChanged = true;
    drain(lifetime);
}

void PresetSessionPublication::morphControlChanged() {
    const auto lifetime = state;
    lifetime->morphControlChanged = true;
    drain(lifetime);
}

void PresetSessionPublication::beginLoad() {
    state->loading = true;
    state->refreshes.clear();
    state->surfaceRepaints = 0;
    state->envelopeSurfaceChanged = false;
    state->inspectorChanged = false;
    state->displayChanged = false;
    state->stageChanged = false;
    state->reductionChanged = false;
    state->morphGestureChanged = false;
    state->morphControlChanged = false;
}

void PresetSessionPublication::endLoad() {
    state->loading = false;
}

bool PresetSessionPublication::loading() const {
    return state->loading;
}

bool PresetSessionPublication::fail(std::string message) {
    state->error = std::move(message);
    changed(PresetSession::StateChanged | PresetSession::ErrorReported);
    return false;
}

void PresetSessionPublication::clearError() {
    state->error.clear();
}

const std::string& PresetSessionPublication::error() const {
    return state->error;
}

void PresetSessionPublication::drain(const std::shared_ptr<State>& state) {
    if (!state->active || state->loading || state->mutations != 0 || state->delivering) {
        return;
    }
    // Own the bookkeeping independently: a callback may delete the publisher.
    const auto lifetime = state;
    while (lifetime->pending != 0 || !lifetime->refreshes.empty() || lifetime->surfaceRepaints != 0
            || lifetime->envelopeSurfaceChanged || lifetime->inspectorChanged || lifetime->displayChanged
            || lifetime->stageChanged
            || lifetime->reductionChanged || lifetime->morphGestureChanged || lifetime->morphControlChanged) {
        const auto changes = std::exchange(lifetime->pending, 0u);
        const auto refreshes = std::exchange(lifetime->refreshes, {});
        const auto surfaceRepaints = std::exchange(lifetime->surfaceRepaints, 0u);
        const bool envelopeSurfaceChanged = std::exchange(lifetime->envelopeSurfaceChanged, false);
        const bool inspectorChanged = std::exchange(lifetime->inspectorChanged, false);
        const bool displayChanged = std::exchange(lifetime->displayChanged, false);
        const bool stageChanged = std::exchange(lifetime->stageChanged, false);
        const bool reductionChanged = std::exchange(lifetime->reductionChanged, false);
        const bool morphGestureChanged = std::exchange(lifetime->morphGestureChanged, false);
        const bool morphControlChanged = std::exchange(lifetime->morphControlChanged, false);
        const auto message = (changes & PresetSession::ErrorReported) != 0 ? lifetime->error : std::string();
        const auto observers = lifetime->listeners;
        const juce::ScopedValueSetter<bool> notification(lifetime->delivering, true);
        for (const auto& entry : observers) {
            if (const auto slot = entry.lock(); slot != nullptr && slot->listener != nullptr) {
                if (!lifetime->notify(*slot, changes, refreshes, message, surfaceRepaints, envelopeSurfaceChanged,
                                      inspectorChanged, displayChanged, stageChanged, reductionChanged,
                                      morphGestureChanged, morphControlChanged)) {
                    return;
                }
            }
        }
    }
}

bool PresetSessionPublication::notifyGuideInputRetiring(const MeshLibrary::LayerTarget& target) {
    const auto lifetime = state;
    const auto observers = lifetime->listeners;
    for (const auto& entry : observers) {
        if (const auto slot = entry.lock(); slot != nullptr && slot->listener != nullptr) {
            slot->listener->guideInputRetiring(target);
            if (!lifetime->active) {
                return false;
            }
        }
    }
    return true;
}

void PresetSessionPublication::retire() {
    state->active = false;
    state->pending = 0;
    state->surfaceRepaints = 0;
    state->envelopeSurfaceChanged = false;
    state->inspectorChanged = false;
    state->displayChanged = false;
    state->stageChanged = false;
    state->reductionChanged = false;
    state->morphGestureChanged = false;
    state->morphControlChanged = false;
    state->refreshes.clear();
    for (const auto& entry : state->listeners) {
        if (const auto slot = entry.lock()) {
            slot->listener = nullptr;
        }
    }
    state->listeners.clear();
}

}
