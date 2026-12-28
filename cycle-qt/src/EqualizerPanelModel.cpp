#include <QObject>

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/EqualizerPresentation.h>

#include "EqualizerPanelModel.h"

namespace CycleQt {
namespace {
    EffectPanelModel::Presentation presentation(CycleEngineBootstrap& engine) {
        auto& source = engine.audioSource();
        const double tension = engine.repository().get<AppConstants>("AppConstants")
                .getAppConstant(Constants::FreqTensionScale);
        return [&source, tension](int index, int width) {
            const int band = index % Equalizer::numPartitions;
            double gain;
            double frequency;
            {
                const juce::ScopedLock command(source.getLock());
                const auto& equalizer = source.getEqualizer();
                gain = equalizer.getGainTarget(band);
                frequency = equalizer.getFrequencyTarget(band);
            }
            return EqualizerPresentation::knob(index, width, gain, frequency, tension);
        };
    }
}

EqualizerPanelModel::EqualizerPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        EffectPanelModel(engine.audioSource().getEqualizer().parameters(), engine.audioSource(), session,
                         session.equalizerEdits(), PresetSession::EqualizerChanged, presentation(engine), parent) {
    setObjectName(QStringLiteral("equalizerPanelModel"));
}

}
