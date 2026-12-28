#include <Audio/PluginProcessor.h>

#if PLUGIN_MODE
#include <App/SingletonRepo.h>
#include <App/DocumentLibrary.h>
#include <Audio/AudioHub.h>

#include "App/FileManager.h"
#include "App/Initializer.h"
#include "Audio/AudioSourceRepo.h"
#include "Audio/Effects/WaveShaper.h"
#include "Audio/SynthAudioSource.h"
#include "../CycleDefs.h"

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
