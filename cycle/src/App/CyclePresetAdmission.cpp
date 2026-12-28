#include <limits>

#include <App/Doc/EnvelopeDocumentCodec.h>
#include <App/Doc/MeshLayerCodec.h>
#include <App/Doc/PresetJson.h>

#include "CyclePresetAdmission.h"
#include "CycleLayerGroups.h"

namespace CyclePresetAdmission {
    namespace {
        Result inspectGroup(MeshLibrary& factory, const juce::var& group) {
            const auto layers = PresetJson::property(group, "layers");
            const auto type = PresetJson::property(group, "meshType");
            if (group.getDynamicObject() == nullptr || layers.getArray() == nullptr) {
                return { false, "A non-guide group has invalid or missing layers." };
            }
            if (!type.isVoid() && ((!type.isInt() && !type.isInt64())
                    || static_cast<juce::int64>(type) < std::numeric_limits<int>::lowest()
                    || static_cast<juce::int64>(type) > std::numeric_limits<int>::max())) {
                return { false, "A non-guide group has an invalid mesh type." };
            }
            const int meshType = PresetJson::intProperty(group, "meshType", MeshLibrary::TypeMesh);
            if (!MeshLayerCodec::isSupportedMeshType(meshType)) {
                return { false, "A non-guide group has an unsupported mesh type." };
            }
            for (const auto& layer : *layers.getArray()) {
                const auto result = MeshLayerCodec::inspectJSON(factory, meshType, layer,
                        MeshLayerCodec::missingMeshPolicy(false));
                if (!result.decoded || !result.topologyComplete) {
                    return { false, "A non-guide mesh cannot be decoded without losing authored geometry." };
                }
            }
            return { true, {} };
        }
    }

    Result inspect(const PresetFileReader::DecodedPreset& input, MeshLibrary& factory) {
        const auto& root = input.root();
        const auto schema = PresetJson::property(root, "schemaVersion");
        const auto preset = PresetJson::property(root, "preset");
        const auto library = PresetJson::property(preset, "meshLibrary");
        const auto groups = PresetJson::property(library, "groups");
        if (root.getDynamicObject() == nullptr || PresetJson::property(root, "format") != juce::var("amaranth-preset")
                || !schema.isInt() || static_cast<int>(schema) != 2 || preset.getDynamicObject() == nullptr
                || library.getDynamicObject() == nullptr || groups.getArray() == nullptr
                || groups.getArray()->size() <= LayerGroups::GroupTime) {
            return { false, "Invalid or unsupported preset document." };
        }
        for (int index = 0; index < groups.getArray()->size(); ++index) {
            if (index != factory.getGroupBindings().guideCurve) {
                const auto result = inspectGroup(factory, groups.getArray()->getReference(index));
                if (!result.accepted) {
                    return result;
                }
            }
        }
        const auto envelopes = PresetJson::property(preset, "envelopeProps");
        // Invalid outer envelope sections are ignored by the ordered Document reader.
        if (envelopes.getDynamicObject() != nullptr
                && PresetJson::property(envelopes, "groups").getDynamicObject() != nullptr) {
            const auto result = EnvelopeDocumentCodec::inspectJSON(factory, envelopes);
            if (!result.decoded || !result.topologyComplete) {
                return { false, "An envelope override cannot be decoded without losing authored geometry." };
            }
        }
        return { true, {} };
    }
}
