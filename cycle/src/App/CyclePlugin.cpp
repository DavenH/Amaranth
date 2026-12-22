#include <Audio/PluginProcessor.h>

#if PLUGIN_MODE
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>

#include "App/FileManager.h"
#include "App/Initializer.h"
#include "Audio/AudioSourceRepo.h"
#include "../CycleDefs.h"

PluginProcessor::PluginProcessor() :
        suspendStateRead(false)
    ,   totalLatency(0)
    ,   presetOpenTime(0)
    ,   creationTime(Time::currentTimeMillis())
    ,   initializer(std::make_unique<Initializer>())
    ,   repo(initializer->getSingletonRepo()) {
    lastPosInfo.resetToDefault();
    repo->setPluginProcessor(this);
    initializer->init();
    audioHub = &getObj(AudioHub);
    getObj(FileManager).openDefaultPreset();
    getObj(AudioSourceRepo).setAudioProcessor(AudioSourceRepo::SynthSource);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new PluginProcessor();
}
#endif
