#pragma once

#include <functional>
#include <memory>
#include <string>

#include "PresetSession.h"

namespace CycleQt {

// Control-thread publication only. Queued messages and in-flight scopes own
// bookkeeping, never the session, its command services or the engine.
class PresetSessionPublication final {
    struct State;

public:
    class Scope final {
    public:
        explicit Scope(PresetSessionPublication& publication);
        explicit Scope(std::shared_ptr<State> state);
        ~Scope();
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

    private:
        std::shared_ptr<State> state;
    };

    PresetSessionPublication();
    ~PresetSessionPublication();
    PresetSessionPublication(const PresetSessionPublication&) = delete;
    PresetSessionPublication& operator=(const PresetSessionPublication&) = delete;

    std::function<std::shared_ptr<void>()> historyScopeFactory() const;
    std::unique_ptr<PresetSession::Subscription> subscribe(PresetSession::Listener& listener);
    void changed(unsigned flags);
    void queueSourceRefresh(PresetSession::SourceLayerRefresh refresh);
    void vertexChanged(const MeshLibrary::LayerTarget& target, bool prepared, bool globalRefresh,
                       PresetSession::SourceLayerRefresh::Graphics route,
                       const std::shared_ptr<const void>& preparedProduct = {});
    void surfaceAuthoringChanged(unsigned repaints);
    void envelopeSurfaceChanged();
    void vertexInspectorChanged();
    void vertexDisplayChanged();
    void processingStageChanged();
    void detailReductionChanged();
    void morphGestureChanged();
    void morphControlChanged();
    void beginLoad();
    void endLoad();
    bool loading() const;
    bool fail(std::string message);
    void clearError();
    const std::string& error() const;
    bool notifyGuideInputRetiring(const MeshLibrary::LayerTarget& target);
    void retire();

private:
    static void drain(const std::shared_ptr<State>& state);

    std::shared_ptr<State> state;
};

}
