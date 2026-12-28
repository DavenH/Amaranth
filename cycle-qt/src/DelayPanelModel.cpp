#include <QObject>

#include <App/CycleEngineBootstrap.h>
#include <Audio/Effects/Delay.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/DelayPresentation.h>

#include "DelayPanelModel.h"

namespace CycleQt {

DelayPanelModel::DelayPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        EffectPanelModel(engine.audioSource().getDelay().parameters(), engine.audioSource(), session,
                         session.delayEdits(), PresetSession::DelayChanged, DelayPresentation::knob, parent) {
    setObjectName(QStringLiteral("delayPanelModel"));
}

}
