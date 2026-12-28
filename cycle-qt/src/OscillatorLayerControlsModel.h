#pragma once

#include <memory>

#include <QObject>
#include <QVariantMap>

#include <App/SpectrumGraphicSource.h>
#include <App/SourceLayerMembership.h>
#include <Audio/OscillatorLayerState.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

class OscillatorLayerControlsModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(int mode READ mode NOTIFY changed)
    Q_PROPERTY(bool modeApplicable READ modeApplicable NOTIFY changed)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(bool canMutateLayers READ canMutateLayers NOTIFY changed)
    Q_PROPERTY(int scratchChannel READ scratchChannel NOTIFY changed)
    Q_PROPERTY(bool speedApplicable READ speedApplicable NOTIFY changed)

public:
    enum class Domain { Time, Spectrum };
    Q_ENUM(Domain)

    OscillatorLayerControlsModel(CycleEngineBootstrap& engine, PresetSession& session,
                                 Domain domain, QObject* parent = nullptr);
    ~OscillatorLayerControlsModel() override;

    bool active() const { return m_state.active; }
    int mode() const { return m_state.mode; }
    bool modeApplicable() const { return m_state.modeApplicable; }
    bool valid() const { return m_state.valid(); }
    int scratchChannel() const { return m_state.scratchChannel; }
    bool speedApplicable() const { return m_state.speedApplicable; }
    Q_INVOKABLE QVariantMap captureTarget() const;
    Q_INVOKABLE bool setActive(const QVariantMap& target, bool active);
    Q_INVOKABLE bool setMode(const QVariantMap& target, int mode);
    Q_INVOKABLE bool commandMode(int mode);
    Q_INVOKABLE QVariantMap captureScratchMenu() const;
    Q_INVOKABLE bool setScratch(const QVariantMap& source, const QVariantMap& destination);
    bool canMutateLayers() const { return m_membership.canMutate(m_state.target); }
    Q_INVOKABLE bool addLayer(const QVariantMap& target);
    Q_INVOKABLE bool removeLayer(const QVariantMap& target);
    Q_INVOKABLE bool moveLayer(const QVariantMap& target, bool up);

Q_SIGNALS:
    void changed();
    void scratchChoicesInvalidated();

private:
    int currentGroup() const;
    bool apply(const QVariantMap& target, OscillatorLayerState::Edit edit, int value);
    bool changeMembership(const QVariantMap& target, bool adding);
    void refresh();
    void queueRefresh(int group);
    void structureChanged(int group);
    void sessionChanged(unsigned changes) override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void layerChanged(int group, int index) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void layerAdded(int group, int index) override;
    void layerRemoved(int group, int index) override;
    void effectiveMeshChanged(int group, Mesh* mesh) override;

    bool m_refreshQueued {};
    Domain m_domain;
    OscillatorLayerState::Snapshot m_state;
    SpectrumGraphicSource m_spectrum;
    SourceLayerMembership m_membership;
    OscillatorLayerState& m_layers;
    PresetSession& m_session;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
