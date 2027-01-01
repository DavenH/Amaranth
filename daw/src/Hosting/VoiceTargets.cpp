#include <pluginterfaces/vst/ivstcomponent.h>

#include "Hosting/VoiceTargets.h"
#include "Project/Project.h"
#include "Midi/VoiceModulation.h"
#include "../../../sdk/state-provider/v1/IStateProvider.h"

namespace Daw {

using namespace juce;

namespace {

struct ProviderRequest final : ExtensionsVisitor {
    var input, output;

    static void PLUGIN_API receive(void* context, const char* bytes, Steinberg::uint32 size) {
        if (bytes && size && size <= 64 * 1024 * 1024) {
            *static_cast<var*>(context) = JSON::parse(String::fromUTF8(bytes, (int) size));
        }
    }

    void visitVST3Client(const VST3Client& client) override {
        void* result = nullptr;
        auto* component = client.getIComponentPtr();
        if (!component || component->queryInterface(Amaranth::IStateProvider_iid, &result) != Steinberg::kResultOk || !result) {
            return;
        }
        auto* provider = static_cast<Amaranth::IStateProvider*>(result);
        const ScopeGuard release { [provider] { provider->release(); } };
        const auto json = JSON::toString(input, true);
        provider->request(json.toRawUTF8(), (Steinberg::uint32) json.getNumBytesAsUTF8(), &output, receive);
    }
};

}

var providerRequest(AudioPluginInstance& processor, const var& input) {
    ProviderRequest request;
    request.input = input;
    processor.getExtensions(request);
    return request.output;
}

VoiceTargets voiceTargets(AudioPluginInstance* processor) {
    VoiceTargets result;
    if (!processor) {
        return result;
    }
    const auto reply = providerRequest(*processor, object({ { "api", 1 }, { "method", "voiceTargets" },
            { "transport", Amaranth::VoiceModulation::transport } }));
    if (!(bool) reply["ok"] || reply["transport"] != Amaranth::VoiceModulation::transport) {
        return result;
    }
    result.supported = true;
    if (const auto* targets = reply["targets"].getArray()) {
        for (const auto& item : *targets) {
            const int slot = item["slot"];
            if (item["slot"].isInt() && isPositiveAndBelow(slot, Amaranth::VoiceModulation::slots)) {
                result.names.emplace(Amaranth::VoiceModulation::firstUtility + slot, item["name"].toString());
            }
        }
    }
    return result;
}

}
