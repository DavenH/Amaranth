#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/CycleEngineBootstrap.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/ParameterUpdatePolicy.h>
#include <Util/CycleEnums.h>

#include "SourceLayerParameterEdits.h"
#include "EngineParameterModels.h"

namespace CycleQt {

SourceLayerParameterEdits::SourceLayerParameterEdits(SessionHistory& history, CycleEngineBootstrap& engine,
                                                 bool spectral, Publish publish) :
        m_spectral (spectral)
    ,   m_history  (history)
    ,   m_engine   (engine)
    ,   m_owner    (engine.repository().get<OscillatorLayerState>("OscillatorLayerState"))
    ,   m_settings (engine.repository().get<Settings>("Settings"))
    ,   m_time     (engine.repository())
    ,   m_spectrum (engine.repository())
    ,   m_publish  (std::move(publish))
    ,   m_edits    (history, EngineParameterModels::sourceLayerParameters(m_owner,
                [this] { return currentGroup(); },
                [this](const auto& target) { m_target = target; },
                [this](const auto& target) { assigned(target); }),
                [this] { m_publish({ {}, false }); }) {
    m_subscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
}

SourceLayerParameterEdits::~SourceLayerParameterEdits() = default;

int SourceLayerParameterEdits::currentGroup() const {
    return m_spectral ? m_spectrum.currentGroup() : LayerGroups::GroupTime;
}

OscillatorLayerState::Snapshot SourceLayerParameterEdits::snapshot() const {
    return m_owner.snapshot(currentGroup());
}

bool SourceLayerParameterEdits::currentTarget() const {
    return m_target && m_target->group == currentGroup() && m_owner.isCurrentTarget(*m_target);
}

void SourceLayerParameterEdits::detail(const OscillatorLayerState::Target& target, bool reduced) {
    if (!m_engine.hasGraphicRasterizers()) {
        return;
    }
    if (target.group == LayerGroups::GroupTime) {
        m_time.setParameterDetail(reduced);
    } else {
        m_spectrum.setParameterDetail(target.group, reduced);
    }
}

void SourceLayerParameterEdits::assigned(const OscillatorLayerState::Target& target) {
    const auto scope = m_history.operation();
    const bool eligible = m_owner.shouldRefreshParameterGraphics(target);
    if (eligible && m_phase == Phase::Idle) {
        detail(target, false);
    }
    if (scope.retiring()) {
        return;
    }
    const auto phase = m_phase == Phase::Live ? ParameterUpdatePolicy::Phase::Live : ParameterUpdatePolicy::Phase::Finish;
    const bool graphics = ParameterUpdatePolicy::requestsGraphics(phase, eligible,
            m_settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0);
    m_publish({ target, graphics });
}

void SourceLayerParameterEdits::finishDetail(const std::optional<OscillatorLayerState::Target>& target) {
    if (target && ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Finish,
            m_owner.shouldRefreshParameterGraphics(*target), true)) {
        detail(*target, false);
        m_publish({ *target, true });
    }
}

bool SourceLayerParameterEdits::begin(int index) {
    const auto scope = m_history.operation();
    const bool began = m_edits.begin(index);
    if (began && m_target && ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Begin,
            m_owner.shouldRefreshParameterGraphics(*m_target),
            m_settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0)) {
        detail(*m_target, true);
    }
    return began;
}

bool SourceLayerParameterEdits::update(double value) {
    const auto scope = m_history.operation();
    if (active() && !currentTarget()) {
        cancel();
        return false;
    }
    m_phase = Phase::Live;
    const bool updated = m_edits.update(value);
    m_phase = Phase::Idle;
    return updated;
}

bool SourceLayerParameterEdits::commit() {
    const auto scope = m_history.operation();
    if (active() && !currentTarget()) {
        cancel();
        return false;
    }
    const auto target = m_target;
    const bool wasActive = active();
    m_phase = Phase::Final;
    const bool committed = m_edits.commit();
    if (wasActive && !active()) {
        finishDetail(target);
        m_target.reset();
    }
    m_phase = Phase::Idle;
    return committed;
}

bool SourceLayerParameterEdits::cancel() {
    const auto scope = m_history.operation();
    const auto target = m_target;
    const bool wasActive = active();
    m_phase = Phase::Final;
    const bool cancelled = m_edits.cancel();
    if (wasActive && !active()) {
        finishDetail(target);
        m_target.reset();
    }
    m_phase = Phase::Idle;
    return cancelled;
}

bool SourceLayerParameterEdits::setValue(int index, double value) {
    const auto scope = m_history.operation();
    const bool changed = m_edits.setValue(index, value);
    if (!active()) {
        m_target.reset();
    }
    return changed;
}

void SourceLayerParameterEdits::cancelIfRetargeted() {
    if (active() && !currentTarget()) {
        cancel();
    }
}

void SourceLayerParameterEdits::layerChanged(int, int) { cancelIfRetargeted(); }
void SourceLayerParameterEdits::layerAdded(int, int) { cancelIfRetargeted(); }
void SourceLayerParameterEdits::layerRemoved(int, int) { cancelIfRetargeted(); }
void SourceLayerParameterEdits::effectiveMeshChanged(int, Mesh*) { cancelIfRetargeted(); }

}
