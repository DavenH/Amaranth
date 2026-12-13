#include "Runtime/NodeModuleRegistry.h"

#include <utility>

namespace CycleV2 {

namespace {

NodeModuleDescriptor descriptor(
        NodeKind kind,
        AudioModuleRole audioRole,
        PreviewModuleRole previewRole,
        PreviewContract previewContract,
        NodeExecutionTrait executionTrait,
        AudioProcessingScope processingScope,
        AudioProcessingCapability processingCapability,
        bool executable,
        bool previewable,
        String cycle1Reference = {}) {
    return {
            kind,
            audioRole,
            previewRole,
            previewContract,
            executionTrait,
            processingScope,
            processingCapability,
            executable,
            previewable,
            cycle1Reference.isNotEmpty(),
            std::move(cycle1Reference)
    };
}

}

NodeModuleDescriptor NodeModuleRegistry::descriptorFor(NodeKind kind) const {
    const auto* definition = NodeDefinitionRegistry::instance().find(kind);
    if (definition == nullptr) {
        definition = NodeDefinitionRegistry::instance().find(NodeKind::GenericProcessor);
    }
    jassert(definition != nullptr);
    return descriptor(
            definition->kind,
            definition->audioRole,
            definition->previewRole,
            definition->previewContract,
            definition->executionTrait,
            definition->processingScope,
            definition->processingCapability,
            definition->executable,
            definition->previewable,
            definition->cycle1Reference);
}

String labelForAudioModuleRole(AudioModuleRole role) {
    switch (role) {
        case AudioModuleRole::None:              return "None";
        case AudioModuleRole::VoiceContext:      return "Voice Context";
        case AudioModuleRole::ModulationSource:  return "Modulation Source";
        case AudioModuleRole::ModulationTriple:  return "Modulation Triple";
        case AudioModuleRole::WaveSource:        return "Wave Source";
        case AudioModuleRole::ImageSource:       return "Image Source";
        case AudioModuleRole::MeshSource:        return "Mesh Source";
        case AudioModuleRole::SpectralLayer:     return "Spectral Layer";
        case AudioModuleRole::Fft:               return "FFT";
        case AudioModuleRole::Ifft:              return "IFFT";
        case AudioModuleRole::Add:               return "Add";
        case AudioModuleRole::Multiply:          return "Multiply";
        case AudioModuleRole::Envelope:          return "Envelope";
        case AudioModuleRole::ImpulseResponse:   return "Impulse Response";
        case AudioModuleRole::Waveshaper:        return "Waveshaper";
        case AudioModuleRole::Unison:            return "Unison";
        case AudioModuleRole::Reverb:            return "Reverb";
        case AudioModuleRole::Compressor:        return "Compressor";
        case AudioModuleRole::Delay:             return "Delay";
        case AudioModuleRole::Equalizer:         return "Equalizer";
        case AudioModuleRole::StereoSplit:       return "Stereo Split";
        case AudioModuleRole::StereoJoin:        return "Stereo Join";
        case AudioModuleRole::GlobalInput:       return "Global Input";
        case AudioModuleRole::GlobalOutput:      return "Global Out";
        case AudioModuleRole::Gain:              return "Gain";
        case AudioModuleRole::GenericProcessor:  return "Generic Processor";
        default:                                 return "Unknown";
    }
}

String labelForPreviewModuleRole(PreviewModuleRole role) {
    switch (role) {
        case PreviewModuleRole::None:              return "None";
        case PreviewModuleRole::VoiceContext:      return "Voice Context";
        case PreviewModuleRole::ModulationSource:  return "Modulation Source";
        case PreviewModuleRole::Waveform:          return "Waveform";
        case PreviewModuleRole::Image:             return "Image";
        case PreviewModuleRole::MeshSurface:       return "Mesh Surface";
        case PreviewModuleRole::SpectrumMagnitude: return "Spectrum Magnitude";
        case PreviewModuleRole::SpectrumPhase:     return "Spectrum Phase";
        case PreviewModuleRole::Envelope:          return "Envelope";
        case PreviewModuleRole::ImpulseResponse:   return "Impulse Response";
        case PreviewModuleRole::Waveshaper:        return "Waveshaper";
        case PreviewModuleRole::ReverbSpectrogram: return "Reverb Spectrogram";
        case PreviewModuleRole::EqualizerResponse: return "Equalizer Response";
        case PreviewModuleRole::SignalSpy:         return "Signal Spy";
        case PreviewModuleRole::OutputMeters:      return "Output Meters";
        case PreviewModuleRole::Generic:           return "Generic";
        default:                                   return "Unknown";
    }
}

}
