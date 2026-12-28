#pragma once

#include <memory>

#include <QObject>
#include <QStringList>
#include <QVariantList>

#include <App/MeshLibrary.h>
#include <Audio/OscillatorLayerState.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

class SourceLayerParameterEdits;

class SourceLayerParametersModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(QVariantList values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QStringList captions READ captions NOTIFY valuesChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY valuesChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY valuesChanged)
    Q_PROPERTY(bool magnitude READ magnitude NOTIFY valuesChanged)
    Q_PROPERTY(bool rangeApplicable READ rangeApplicable NOTIFY valuesChanged)

public:
    enum class Domain { Time, Spectrum };
    Q_ENUM(Domain)

    SourceLayerParametersModel(CycleEngineBootstrap& engine, PresetSession& session, Domain domain, QObject* parent = nullptr);
    ~SourceLayerParametersModel() override;

    QVariantList values() const;
    QStringList captions() const;
    bool editing() const;
    bool valid() const { return m_state.valid(); }
    bool magnitude() const;
    bool rangeApplicable() const { return m_state.rangeApplicable; }
    Q_INVOKABLE bool beginEdit(int index);
    Q_INVOKABLE bool updateValue(double value);
    Q_INVOKABLE bool commitEdit();
    Q_INVOKABLE bool cancelEdit();
    Q_INVOKABLE bool setValue(int index, double value);
    Q_INVOKABLE QString describe(int index, double value) const;

Q_SIGNALS:
    void valuesChanged();

private:
    void refresh();
    void queueRefresh();
    void sessionChanged(unsigned changes) override;
    void layerChanged(int group, int index) override;
    void layerAdded(int group, int index) override;
    void layerRemoved(int group, int index) override;
    void effectiveMeshChanged(int group, Mesh* mesh) override;

    const bool m_spectral;
    bool m_refreshQueued {};
    OscillatorLayerState::Snapshot m_state;
    PresetSession& m_session;
    SourceLayerParameterEdits& m_edits;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
