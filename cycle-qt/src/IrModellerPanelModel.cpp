#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/IrModeller.h>
#include <Audio/SynthAudioSource.h>
#include <UI/IConsole.h>
#include <UI/Presentation/IrModellerPresentation.h>

#include "IrModellerPanelModel.h"
#include "domain/EngineParameterModels.h"

namespace CycleQt {
namespace {
    int loadWaveResource(IrModeller& owner, const QString& filename) {
        const auto path = filename.toUtf8();
        const IrModeller::ResourceAccess access(owner);
        const int result = owner.loadWaveFile(juce::String::fromUTF8(path.constData(), int(path.size())));
        if (result >= 0) {
            owner.prepareInactiveResourceUpdates();
        }
        return result;
    }

    EffectPanelModel::OwnerFacet irModellerOwner(IrModeller& effect, SynthAudioSource& source) {
        auto& owner = effect.parameters();
        const auto commands = EngineParameterModels::irModellerParameters(owner, source.getLock());
        return {
            owner.parameterCount(),
            [&owner] {
                const auto state = owner.snapshot();
                return QVariantList {
                    state.parameterValue(IrModeller::Length), state.parameterValue(IrModeller::Postamp),
                    state.parameterValue(IrModeller::Highpass)
                };
            },
            [&effect] { return effect.willBeEnabled(); },
            [set = commands.set](int index) {
                return set(index, IrModellerState::resetValue(index)).targetChanged;
            },
            [&effect] { return effect.setEnabled(!effect.willBeEnabled(), true); }
        };
    }
}

IrModellerPanelModel::IrModellerPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        EffectPanelModel(irModellerOwner(engine.audioSource().getIrModeller(), engine.audioSource()), session,
                         session.irModellerEdits(), PresetSession::IrModellerChanged, IrModellerPresentation::parameter, parent)
    ,   m_owner         (engine.audioSource().getIrModeller())
    ,   m_repository    (engine.repository())
    ,   m_session       (session) {
    setObjectName(QStringLiteral("irModellerPanelModel"));
}

bool IrModellerPanelModel::waveLoaded() const {
    return m_owner.isWavLoaded();
}

bool IrModellerPanelModel::usingWave() const {
    return m_owner.isUsingWave();
}

QString IrModellerPanelModel::wavePath() const {
    return QString::fromUtf8(m_owner.parameters().snapshot().wavePath.toRawUTF8());
}

double IrModellerPanelModel::rawLength() const {
    return m_owner.parameters().commandValue(IrModeller::Length);
}

int IrModellerPanelModel::lengthSamples() const {
    return m_owner.commandedImpulseLength();
}

int IrModellerPanelModel::waveSampleCount() const {
    const auto product = m_owner.waveProduct();
    return product != nullptr ? product->samples().size() : 0;
}

bool IrModellerPanelModel::loadWaveFile(const QUrl& file) {
    if (m_session.isEditing()) {
        return false;
    }
    if (!file.isLocalFile()) {
        Q_EMIT errorOccurred(tr("Choose a local audio impulse file."));
        return false;
    }

    const QPointer<IrModellerPanelModel> alive(this);
    const int result = loadWaveResource(m_owner, file.toLocalFile());
    if (!alive) {
        return false;
    }
    if (result < 0) {
        m_repository.getConsole().write("Failed to load audio file", IConsole::DefaultPriority);
        return false;
    }
    m_session.markModified(PresetSession::IrModellerChanged);
    return true;
}

bool IrModellerPanelModel::unloadWave() {
    if (m_session.isEditing() || (!waveLoaded() && !usingWave())) {
        return false;
    }

    const QPointer<IrModellerPanelModel> alive(this);
    auto& owner = m_owner;
    {
        const IrModeller::ResourceAccess access(owner);
        owner.setPendingAction(IrModeller::unloadWav);
        owner.prepareInactiveResourceUpdates();
    }
    if (!alive) {
        return false;
    }
    m_session.markModified(PresetSession::IrModellerChanged);
    return true;
}

}
