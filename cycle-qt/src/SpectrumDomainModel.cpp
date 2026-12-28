#include <App/CycleEngineBootstrap.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/OscillatorLayerState.h>
#include <Util/CycleEnums.h>

#include "SpectrumDomainModel.h"

namespace CycleQt {

SpectrumDomainModel::SpectrumDomainModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject     (parent)
    ,   m_layers    (engine.repository().get<OscillatorLayerState>("OscillatorLayerState"))
    ,   m_settings  (engine.repository().get<Settings>("Settings"))
    ,   m_session   (session) {
    setObjectName(QStringLiteral("spectrumDomainModel"));
    m_magnitude = m_settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) == 1;
    refreshAvailability();
    m_subscription = session.subscribe(*this);
}

SpectrumDomainModel::~SpectrumDomainModel() = default;

bool SpectrumDomainModel::selectMagnitude(bool magnitude) {
    return m_session.selectSpectrumDomain(magnitude);
}

void SpectrumDomainModel::sessionChanged(unsigned changes) {
    bool stateChanged = false;
    if ((changes & (PresetSession::DocumentChanged | PresetSession::GeometryChanged
            | PresetSession::TimeLayerActiveChanged | PresetSession::MagnitudeLayerActiveChanged
            | PresetSession::PhaseLayerActiveChanged | PresetSession::SpectralLayerModeChanged)) != 0) {
        stateChanged = refreshAvailability();
    }
    if ((changes & (PresetSession::DocumentChanged | PresetSession::SpectrumDomainChanged)) != 0) {
        const bool magnitude = m_settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) == 1;
        stateChanged |= m_magnitude != magnitude;
        m_magnitude = magnitude;
    }
    if (stateChanged) {
        Q_EMIT changed();
    }
}

bool SpectrumDomainModel::refreshAvailability() {
    OscillatorLayerState::ScanWork work;
    const auto available = m_layers.availability(&work);
    m_availabilityLayerVisits += work.timeVisits + work.magnitudeVisits + work.phaseVisits;
    const bool changed = m_magnitudePowered != available.magnitude || m_phasePowered != available.phase;
    m_magnitudePowered = available.magnitude;
    m_phasePowered = available.phase;
    return changed;
}

}
