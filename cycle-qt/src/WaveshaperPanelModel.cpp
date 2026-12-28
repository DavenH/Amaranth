#include <QObject>

#include <App/CycleEngineBootstrap.h>
#include <Audio/Effects/WaveShaper.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/WaveshaperPresentation.h>

#include "WaveshaperPanelModel.h"
#include "domain/EngineParameterModels.h"

namespace CycleQt {
namespace {
    EffectPanelModel::OwnerFacet waveshaperOwner(Waveshaper& effect, SynthAudioSource& source) {
        auto& owner = effect.parameters();
        const auto commands = EngineParameterModels::waveshaperParameters(owner, source.getLock());
        return {
            owner.parameterCount(),
            [&owner] {
                const auto state = owner.snapshot();
                return QVariantList {
                    state.parameterValue(Waveshaper::Preamp), state.parameterValue(Waveshaper::Postamp)
                };
            },
            [&effect] { return effect.isEnabled(); },
            [set = commands.set](int index) {
                return set(index, WaveshaperState::resetValue(index)).targetChanged;
            },
            [&effect] { return effect.setEnabled(!effect.isEnabled(), true); }
        };
    }
}

WaveshaperPanelModel::WaveshaperPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        EffectPanelModel(waveshaperOwner(engine.audioSource().getWaveshaper(), engine.audioSource()), session,
                         session.waveshaperEdits(), PresetSession::WaveshaperChanged, WaveshaperPresentation::knob, parent)
    ,   m_owner         (engine.audioSource().getWaveshaper())
    ,   m_source        (engine.audioSource())
    ,   m_session       (session) {
    setObjectName(QStringLiteral("waveshaperPanelModel"));
}

int WaveshaperPanelModel::oversampleFactor() const {
    return m_owner.getOversampleFactor();
}

bool WaveshaperPanelModel::setOversampleFactor(int factor) {
    if (factor != 1 && factor != 2 && factor != 4 && factor != 8) {
        return false;
    }
    bool accepted;
    bool changed;
    {
        const juce::ScopedLock command(m_source.getLock());
        const int before = m_owner.getOversampleFactor();
        // Reapply even the stored factor: the owner retains filter preparation
        // and the pending audio-thread update, just like the original selector.
        m_owner.setPendingOversampleFactor(factor);
        const int after = m_owner.getOversampleFactor();
        accepted = after == factor;
        changed = after != before;
    }

    if (changed) {
        m_session.markModified(PresetSession::WaveshaperChanged);
    }
    return accepted;
}

}
