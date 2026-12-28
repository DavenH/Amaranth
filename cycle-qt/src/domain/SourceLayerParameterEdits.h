#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <App/MeshLibrary.h>
#include <App/SpectrumGraphicSource.h>
#include <App/TimeGraphicSource.h>
#include <Audio/OscillatorLayerState.h>

#include "ParameterEdits.h"

class Settings;
class SingletonRepo;
class CycleEngineBootstrap;

namespace CycleQt {

// Session-owned gesture lifecycle over bound scalar history. The original owner
// decides mutation/gates; original graphic sources dispatch detail, never DSP here.
class SourceLayerParameterEdits final : private MeshLibrary::Listener {
public:
    struct Change {
        std::optional<OscillatorLayerState::Target> target;
        bool graphics {};
    };
    using Publish = std::function<void(const Change&)>;

    SourceLayerParameterEdits(SessionHistory& history, CycleEngineBootstrap& engine, bool spectral, Publish publish);
    ~SourceLayerParameterEdits() override;

    OscillatorLayerState::Snapshot snapshot() const;
    bool active() const { return m_edits.active(); }
    ParameterEdits::Counts operationCounts() const { return m_edits.operationCounts(); }
    bool begin(int index);
    bool update(double value);
    bool commit();
    bool cancel();
    bool setValue(int index, double value);
    void cancelIfRetargeted();

private:
    enum class Phase { Idle, Live, Final };

    int currentGroup() const;
    bool currentTarget() const;
    void assigned(const OscillatorLayerState::Target& target);
    void finishDetail(const std::optional<OscillatorLayerState::Target>& target);
    void detail(const OscillatorLayerState::Target& target, bool reduced);
    void layerChanged(int group, int index) override;
    void layerAdded(int group, int index) override;
    void layerRemoved(int group, int index) override;
    void effectiveMeshChanged(int group, Mesh* mesh) override;

    const bool m_spectral;
    Phase m_phase { Phase::Idle };
    SessionHistory& m_history;
    CycleEngineBootstrap& m_engine;
    OscillatorLayerState& m_owner;
    Settings& m_settings;
    TimeGraphicSource m_time;
    SpectrumGraphicSource m_spectrum;
    Publish m_publish;
    std::optional<OscillatorLayerState::Target> m_target;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_subscription;
    ParameterEdits m_edits;
};

}
