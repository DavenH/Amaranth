#include <QObject>

#include <App/CycleEngineBootstrap.h>
#include <Audio/Effects/Reverb.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/ReverbPresentation.h>

#include "ReverbPanelModel.h"

namespace CycleQt {

ReverbPanelModel::ReverbPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        EffectPanelModel(engine.audioSource().getReverb().parameters(), engine.audioSource(), session,
                         session.reverbEdits(), PresetSession::ReverbChanged, ReverbPresentation::knob, parent) {
    setObjectName(QStringLiteral("reverbPanelModel"));
}

}
