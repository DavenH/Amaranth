#include "Runtime/NodeAudioProcessor.h"

#include "Runtime/AudioProcessorFactories.h"

namespace CycleV2 {

void NodeAudioProcessor::prepareExecution(const AudioExecutionSpec&) {
}

void NodeAudioProcessor::adoptConfiguration(const PublishedNodeConfiguration&) {
}

bool NodeAudioProcessor::serviceNonRealtimePreparation() {
    return false;
}

bool NodeAudioProcessor::isVoiceActive() const {
    return false;
}

const CycleEnvelopePlaybackSource* NodeAudioProcessor::cycleEnvelopePlaybackSource() const {
    return nullptr;
}

const SignalTraversalGrid* NodeAudioProcessor::probeTraversalGrid(
        const AudioProcessContext&,
        size_t) const {
    return nullptr;
}

std::unique_ptr<NodeAudioProcessor> NodeAudioProcessorFactory::create(AudioModuleRole role) const {
    using Factory = std::unique_ptr<NodeAudioProcessor> (*)();

    struct Registration {
        AudioModuleRole role;
        Factory factory;
    };

    static const Registration registrations[] {
            { AudioModuleRole::WaveSource, createWaveSourceAudioProcessor },
            { AudioModuleRole::ImageSource, createImageSourceAudioProcessor },
            { AudioModuleRole::MeshSource, createTrimeshAudioProcessor },
            { AudioModuleRole::SpectralLayer, createSpectralLayerAudioProcessor },
            { AudioModuleRole::Add, createAddAudioProcessor },
            { AudioModuleRole::Multiply, createMultiplyAudioProcessor },
            { AudioModuleRole::StereoJoin, createStereoJoinAudioProcessor },
            { AudioModuleRole::StereoSplit, createStereoSplitAudioProcessor },
            { AudioModuleRole::GlobalInput, createGlobalInputAudioProcessor },
            { AudioModuleRole::GlobalOutput, createGlobalOutputAudioProcessor },
            { AudioModuleRole::Gain, createGainAudioProcessor },
            { AudioModuleRole::GenericProcessor, createGenericAudioProcessor },
            { AudioModuleRole::VoiceContext, createVoiceContextAudioProcessor },
            { AudioModuleRole::ModulationSource, createModulationSourceAudioProcessor },
            { AudioModuleRole::ModulationTriple, createModulationTripleAudioProcessor },
            { AudioModuleRole::Envelope, createEnvelopeAudioProcessor },
            { AudioModuleRole::Fft, createFftAudioProcessor },
            { AudioModuleRole::Ifft, createIfftAudioProcessor },
            { AudioModuleRole::ImpulseResponse, createImpulseResponseAudioProcessor },
            { AudioModuleRole::Waveshaper, createWaveshaperAudioProcessor },
            { AudioModuleRole::Reverb, createReverbAudioProcessor },
            { AudioModuleRole::Delay, createDelayAudioProcessor },
            { AudioModuleRole::Compressor, createCompressorAudioProcessor },
            { AudioModuleRole::Equalizer, createEqualizerAudioProcessor }
    };

    for (const auto& registration : registrations) {
        if (registration.role == role) {
            return registration.factory();
        }
    }

    return {};
}

}
