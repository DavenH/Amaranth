#pragma once

#include <memory>

#include <QObject>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class OscillatorLayerState;
class Settings;

namespace CycleQt {

// Qt projection of original spectral display navigation. The engine
// and session outlive this serialized control-thread projection.
class SpectrumDomainModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(bool magnitude READ magnitude NOTIFY changed)
    Q_PROPERTY(bool magnitudePowered READ magnitudePowered NOTIFY changed)
    Q_PROPERTY(bool phasePowered READ phasePowered NOTIFY changed)
    Q_PROPERTY(qulonglong availabilityLayerVisits READ availabilityLayerVisits NOTIFY changed)

public:
    SpectrumDomainModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~SpectrumDomainModel() override;

    bool magnitude() const { return m_magnitude; }
    bool magnitudePowered() const { return m_magnitudePowered; }
    bool phasePowered() const { return m_phasePowered; }
    qulonglong availabilityLayerVisits() const { return m_availabilityLayerVisits; }
    Q_INVOKABLE bool selectMagnitude(bool magnitude);

Q_SIGNALS:
    void changed();

private:
    void sessionChanged(unsigned changes) override;
    bool refreshAvailability();

    bool m_magnitude {};
    bool m_magnitudePowered {};
    bool m_phasePowered {};
    qulonglong m_availabilityLayerVisits {};
    OscillatorLayerState& m_layers;
    Settings& m_settings;
    PresetSession& m_session;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
