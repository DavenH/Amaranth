#include <Audio/PluginProcessor.h>

#if PLUGIN_MODE
#include <App/AppConstants.h>
#include <App/SingletonRepo.h>
#include <App/DocumentLibrary.h>
#include <Audio/AudioHub.h>
#include <Audio/CycleHostControls.h>

#include "App/FileManager.h"
#include "App/Initializer.h"
#include "Audio/AudioSourceRepo.h"
#include "Audio/Effects/WaveShaper.h"
#include "Audio/SynthAudioSource.h"
#include "../CycleDefs.h"

#include "UI/Effects/DelayUI.h"
#include "UI/Effects/ReverbUI.h"
#include "UI/Effects/UnisonUI.h"
#include "UI/Panels/ModMatrixPanel.h"
#include "UI/Panels/Morphing/MorphPanel.h"

namespace {

void registerControls(PluginProcessor& processor, SingletonRepo* repo) {
    auto& controls = processor.hostParameters();
    auto& synth = getObj(SynthAudioSource);
    auto& matrix = getObj(ModMatrixPanel);
    auto& morph = getObj(MorphPanel);
    const Amaranth::CycleHostControls targets(processor);
    morph.bindBlue(controls.bind(*targets.blue, *morph.getMorphSlider(),
            [&matrix, &synth](float value) {
                synth.setLastBlueLevel(value);
                matrix.route(value, ModMatrixPanel::ModWheel);
            }, [&morph](float value) { morph.updateModPosition(Vertex::Blue, value); }));

    auto& utilities = matrix.getParamGroup();
    jassert(utilities.getNumParams() == (int) targets.utilities.size());
    for (int i = 0; i < (int) targets.utilities.size(); ++i) {
        utilities.bindHostParameter(i, controls.bind(*targets.utilities[(size_t) i], *utilities.getKnob<Slider>(i),
                [&matrix, i](float value) { matrix.route(value, ModMatrixPanel::Utility + i); },
                [&utilities, i](float value) { utilities.displayHostValue(i, value); }));
    }

    auto& unison = synth.getUnison();
    auto& knobs = getObj(UnisonUI).getParamGroup();
    const auto bindVoice = [&](int index, Amaranth::HostParameter& target) {
        knobs.bindHostParameter(index, controls.bind(target, *knobs.getKnob<Slider>(index),
                [&unison, index](float value) { unison.applyContinuous(index, value, true); },
                [&unison, &knobs, index](float value) {
                    knobs.displayHostValue(index, value);
                    unison.applyContinuous(index, value, false);
                }, [&unison, index] { return index != Unison::Phase || unison.isGroupMode(); },
                [&unison] { return unison.getGraphicParams().phaseScale; }));
    };
    bindVoice(Unison::Width, *targets.width);
    bindVoice(Unison::PanSpread, *targets.pan);
    bindVoice(Unison::Phase, *targets.phase);
    bindVoice(Unison::Jitter, *targets.jitter);
    knobs.setHostControlActive(Unison::Phase, unison.isGroupMode());

    const auto bindEffect = [&](ParameterGroup& ui, Effect& effect, int index, Amaranth::HostParameter& target) {
        ui.bindHostParameter(index, controls.bind(target, *ui.getKnob<Slider>(index),
                [&effect, index](float value) { effect.paramChanged(index, value, true); },
                [&ui, index](float value) { ui.displayHostValue(index, value); }));
    };
    auto& delayUI = getObj(DelayUI).getParamGroup();
    bindEffect(delayUI, synth.getDelay(), CycDelay::Wet, *targets.delayWet);
    bindEffect(delayUI, synth.getDelay(), CycDelay::Feedback, *targets.feedback);
    bindEffect(delayUI, synth.getDelay(), CycDelay::Spin, *targets.spin);
    auto& reverbUI = getObj(ReverbUI).getParamGroup();
    bindEffect(reverbUI, synth.getReverb(), ReverbEffect::Wet, *targets.reverbWet);
    bindEffect(reverbUI, synth.getReverb(), ReverbEffect::Width, *targets.reverbWidth);
}

}

PluginProcessor::PluginProcessor() :
        suspendStateRead(false)
    ,   totalLatency(0)
    ,   initializer(std::make_unique<Initializer>())
    ,   repo(initializer->getSingletonRepo()) {
    lastPosInfo.resetToDefault();
    repo->setPluginProcessor(this);
    initializer->init();
    audioHub = &getObj(AudioHub);
    latencies.add(&getObj(SynthAudioSource).getWaveshaper());
    auto& files = getObj(FileManager);
    files.openDefaultPreset();
    registerControls(*this, repo.get());
    controls.restore();
    getObj(DocumentLibrary).bindPrograms(File(files.getCurrentPresetName()), [&files](const File& file) {
        files.openPreset(file);
    });
    getObj(AudioSourceRepo).setAudioProcessor(AudioSourceRepo::SynthSource);
}

bool PluginProcessor::restoreDocument(InputStream& stream) {
    return getObj(FileManager).openCurrentPreset(&stream);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new PluginProcessor();
}
#endif
