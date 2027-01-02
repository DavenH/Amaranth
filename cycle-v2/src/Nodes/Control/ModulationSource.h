#pragma once

#include <Array/Buffer.h>

#include <array>
#include <optional>

#include "Runtime/NodeAudioProcessor.h"
#include "Runtime/NodePreviewProcessor.h"

namespace CycleV2 {

enum class ModulationSourceMode {
    Unmapped,
    VoiceTime,
    Velocity,
    InverseVelocity,
    KeyScale,
    ModWheel,
    ChannelPressure,
    MidiController,
    Constant
};

struct PreviewControlContext {
    float voiceTime {};
    float velocity { 1.f };
    int noteNumber { 60 };
    int lowestNote { 0 };
    int highestNote { 127 };
    float channelPressure {};
    std::array<float, 128> controllers {};
    bool traverseVoiceTime {};
    double previewReleaseDuration {};
};

struct ModulationSourceConfiguration final : public INodeDspConfiguration {
    ModulationSourceMode mode { ModulationSourceMode::ModWheel };
    int controller { 1 };
    float constant { 0.5f };
    int utilitySlot { -1 };

    AudioModuleRole role() const override { return AudioModuleRole::ModulationSource; }
};

class ModulationSource {
public:
    static ModulationSourceMode modeFromId(const String& id);
    static String idForMode(ModulationSourceMode mode);
    static std::optional<int> controllerFor(
            const ModulationSourceConfiguration& configuration);
    static float normalizeKey(int note, int lowestNote, int highestNote) {
        if (highestNote <= lowestNote) {
            return 0.f;
        }
        return jlimit(0.f, 1.f,
                (float) (note - lowestNote) / (float) (highestNote - lowestNote));
    }
    static float evaluate(
            const ModulationSourceConfiguration& configuration,
            const PreviewControlContext& context);
    static std::shared_ptr<const ModulationSourceConfiguration> buildConfiguration(
            const std::vector<NodeParameter>& parameters);
    static ModulationSourceConfiguration buildConfiguration(
            const std::vector<NodeParameter>& parameters,
            const String& prefix,
            const String& defaultSource);
    static void renderAudioBlock(
            const ModulationSourceConfiguration& configuration,
            const AudioVoiceContext& voice,
            Buffer<float> values,
            int noteOffset = 0);
};

std::unique_ptr<NodeAudioProcessor> createModulationSourceAudioProcessor();
std::unique_ptr<NodePreviewProcessor> createModulationSourcePreviewProcessor();

}
