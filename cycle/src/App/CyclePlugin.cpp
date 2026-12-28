#include <Audio/PluginProcessor.h>

#if PLUGIN_MODE
#include <App/AppConstants.h>
#include <App/SingletonRepo.h>
#include <App/DocumentLibrary.h>
#include <Audio/AudioHub.h>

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

using Group = juce::AudioProcessorParameterGroup;

void registerControls(PluginProcessor& processor, SingletonRepo* repo) {
    auto& controls = processor.hostParameters();
    auto& synth = getObj(SynthAudioSource);
    auto& matrix = getObj(ModMatrixPanel);
    auto& morph = getObj(MorphPanel);
    auto axes = std::make_unique<Group>("morph", "Morph", " / ");
    morph.bindBlue(controls.bind(*axes, "morph.blue", "Morph Blue (Mod Wheel)", 0.f,
            *morph.getMorphSlider(), [&matrix, &synth](float value) {
                synth.setLastBlueLevel(value);
                matrix.route(value, ModMatrixPanel::ModWheel);
            }, [&morph](float value) {
                morph.updateModPosition(Vertex::Blue, value);
            }));
    processor.addParameterGroup(std::move(axes));

    auto modulation = std::make_unique<Group>("mod", "Modulation", " / ");
    auto& utilities = matrix.getParamGroup();
    for (int i = 0; i < utilities.getNumParams(); ++i) {
        const auto number = String(i + 1).paddedLeft('0', 2);
        utilities.bindHostParameter(i, controls.bind(*modulation, "mod.utility" + number,
                "Modulation Utility " + number, 0.f, *utilities.getKnob<Slider>(i),
                [&matrix, i](float value) { matrix.route(value, ModMatrixPanel::Utility + i); },
                [&utilities, i](float value) { utilities.displayHostValue(i, value); }));
    }
    processor.addParameterGroup(std::move(modulation));

    auto voices = std::make_unique<Group>("unison", "Unison", " / ");
    auto& unison = synth.getUnison();
    auto& knobs = getObj(UnisonUI).getParamGroup();
    const auto bindVoice = [&](int index, String id, String name, float initial) {
        const bool detune = index == Unison::Width;
        knobs.bindHostParameter(index, controls.bind(*voices, "unison." + id, "Unison " + name,
                initial, *knobs.getKnob<Slider>(index),
                [&unison, index](float value) { unison.applyContinuous(index, value, true); },
                [&unison, &knobs, index](float value) {
                    knobs.displayHostValue(index, value);
                    unison.applyContinuous(index, value, false);
                }, detune ? (float) getConstant(MaxDetune) : 100.f, detune ? "cents" : "%",
                [&unison, index] { return index != Unison::Phase || unison.isGroupMode(); }));
    };
    bindVoice(Unison::Width, "detune", "Detune", 0.5f);
    bindVoice(Unison::PanSpread, "spread", "Pan Spread", 1.f);
    bindVoice(Unison::Phase, "phase", "Group Phase", 0.5f);
    bindVoice(Unison::Jitter, "jitter", "Jitter", 0.5f);
    processor.addParameterGroup(std::move(voices));

    auto effects = std::make_unique<Group>("effects", "Effects", " / ");
    const auto bindEffect = [&](Group& group, ParameterGroup& ui, Effect& effect,
                                int index, String id, String name, float initial) {
        ui.bindHostParameter(index, controls.bind(group, id, name, initial,
                *ui.getKnob<Slider>(index),
                [&effect, index](float value) { effect.paramChanged(index, value, true); },
                [&ui, index](float value) { ui.displayHostValue(index, value); }));
    };
    auto delay = std::make_unique<Group>("delay", "Delay", " / ");
    auto& delayUI = getObj(DelayUI).getParamGroup();
    bindEffect(*delay, delayUI, synth.getDelay(), CycDelay::Wet, "delay.wet", "Delay Wet", 0.5f);
    bindEffect(*delay, delayUI, synth.getDelay(), CycDelay::Feedback, "delay.feedback", "Delay Feedback", 0.5f);
    bindEffect(*delay, delayUI, synth.getDelay(), CycDelay::Spin, "delay.spin", "Delay Spin", 0.5f);
    effects->addChild(std::move(delay));

    auto reverb = std::make_unique<Group>("reverb", "Reverb", " / ");
    auto& reverbUI = getObj(ReverbUI).getParamGroup();
    bindEffect(*reverb, reverbUI, synth.getReverb(), ReverbEffect::Wet, "reverb.wet", "Reverb Wet", 0.4f);
    bindEffect(*reverb, reverbUI, synth.getReverb(), ReverbEffect::Width, "reverb.width", "Reverb Width", 1.f);
    effects->addChild(std::move(reverb));
    processor.addParameterGroup(std::move(effects));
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
