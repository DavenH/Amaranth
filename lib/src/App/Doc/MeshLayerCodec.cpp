#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "MeshLayerCodec.h"
#include "PresetJson.h"
#include "../../Curve/Mesh/Mesh.h"
#include "../../Curve/Mesh/VertCube.h"

namespace MeshLayerCodec {
    namespace {
        constexpr const char* coordinates[] { "time", "key", "mod", "phase", "amp", "weight" };
        constexpr const char* channels[] { "time", "key", "mod", "phase", "amp", "curve" };

        struct ScopedLayer {
            ScopedLayer(MeshLibrary& library, int meshType) :
                    library (library)
                ,   layer   (library.instantiateLayer(nullptr, meshType)) {
            }

            ~ScopedLayer() {
                library.destroyLayer(layer, false);
            }

            ScopedLayer(const ScopedLayer&) = delete;
            ScopedLayer& operator=(const ScopedLayer&) = delete;

            MeshLibrary& library;
            MeshLibrary::Layer layer;
        };

        bool isInteger(const juce::var& value, juce::int64 minimum, juce::int64 maximum) {
            return (value.isInt() || value.isInt64())
                    && static_cast<juce::int64>(value) >= minimum
                    && static_cast<juce::int64>(value) <= maximum;
        }

        bool isInt(const juce::var& value) {
            return isInteger(value, std::numeric_limits<int>::lowest(), std::numeric_limits<int>::max());
        }

        bool isFiniteNumber(const juce::var& value, double minimum, double maximum) {
            if (!value.isInt() && !value.isInt64() && !value.isDouble()) {
                return false;
            }
            const double number = static_cast<double>(value);
            return std::isfinite(number) && number >= minimum && number <= maximum;
        }

        bool isOptionalFloat(const juce::var& value) {
            return value.isVoid() || isFiniteNumber(value, std::numeric_limits<float>::lowest(),
                                                    std::numeric_limits<float>::max());
        }

        juce::var mainMesh(const juce::var& mesh, int meshType) {
            return meshType == MeshLibrary::TypeEnvelope ? PresetJson::property(mesh, "mainMesh") : mesh;
        }

        bool hasCubeShape(const juce::var& cube) {
            const auto ids = PresetJson::property(cube, "vertexIds");
            if (cube.getDynamicObject() == nullptr || ids.getArray() == nullptr
                    || ids.getArray()->size() != static_cast<int>(VertCube::numVerts)
                    || !std::all_of(ids.getArray()->begin(), ids.getArray()->end(), isInt)) {
                return false;
            }
            for (const char* key : { "guides", "gains" }) {
                const auto property = PresetJson::property(cube, key);
                if (!property.isVoid() && property.getDynamicObject() == nullptr) {
                    return false;
                }
            }
            return true;
        }

        bool hasMeshShape(const juce::var& mesh) {
            const auto vertices = PresetJson::property(mesh, "vertices");
            const auto cubes = PresetJson::property(mesh, "cubes");
            if (mesh.getDynamicObject() == nullptr || vertices.getArray() == nullptr || cubes.getArray() == nullptr) {
                return false;
            }
            for (const auto& vertex : *vertices.getArray()) {
                const auto id = PresetJson::property(vertex, "id");
                if (vertex.getDynamicObject() == nullptr || (!id.isVoid() && !isInt(id))) {
                    return false;
                }
            }
            return std::all_of(cubes.getArray()->begin(), cubes.getArray()->end(), hasCubeShape);
        }

        bool hasFiniteNumerics(const juce::var& mesh) {
            const auto version = PresetJson::property(mesh, "version");
            if (!version.isVoid() && !isFiniteNumber(version, std::numeric_limits<int>::lowest(),
                                                    std::numeric_limits<int>::max())) {
                return false;
            }
            const auto vertices = PresetJson::property(mesh, "vertices");
            for (const auto& vertex : *vertices.getArray()) {
                for (const auto* key : coordinates) {
                    if (!isOptionalFloat(PresetJson::property(vertex, key))) {
                        return false;
                    }
                }
            }
            const auto cubes = PresetJson::property(mesh, "cubes");
            for (const auto& cube : *cubes.getArray()) {
                const auto gains = PresetJson::property(cube, "gains");
                for (const auto* key : channels) {
                    if (!isOptionalFloat(PresetJson::property(gains, key))) {
                        return false;
                    }
                }
            }
            return true;
        }

        bool hasEnvelopeIndices(const juce::var& mesh, int meshType) {
            if (meshType != MeshLibrary::TypeEnvelope) {
                return true;
            }
            for (const char* key : { "loopIndices", "sustainIndices" }) {
                const auto indices = PresetJson::property(mesh, key);
                if (const auto* entries = indices.getArray()) {
                    if (!std::all_of(entries->begin(), entries->end(), isInt)) {
                        return false;
                    }
                }
            }
            return true;
        }

        bool isGuideReference(const juce::var& value) {
            return value.isVoid() || isInteger(value, -1, std::numeric_limits<char>::max());
        }

        bool hasValidGuideReferences(const juce::var& mesh) {
            const auto cubes = PresetJson::property(mesh, "cubes");
            for (const auto& cube : *cubes.getArray()) {
                const auto guides = PresetJson::property(cube, "guides");
                for (const auto* key : channels) {
                    if (!isGuideReference(PresetJson::property(guides, key))) {
                        return false;
                    }
                }
            }
            return true;
        }

        juce::var disableInvalidReferences(const juce::var& mesh, int meshType) {
            auto result = mesh.clone();
            const auto cubes = PresetJson::property(mainMesh(result, meshType), "cubes");
            for (const auto& cube : *cubes.getArray()) {
                const auto guides = PresetJson::property(cube, "guides");
                for (const auto* key : channels) {
                    if (!isGuideReference(PresetJson::property(guides, key))) {
                        guides.getDynamicObject()->setProperty(key, -1);
                    }
                }
            }
            return result;
        }

        bool hasGuideCoordinates(const juce::var& mesh) {
            const auto vertices = PresetJson::property(mesh, "vertices");
            for (const auto& vertex : *vertices.getArray()) {
                for (const char* key : { "phase", "amp", "weight" }) {
                    if (PresetJson::property(vertex, key).isVoid()) {
                        return false;
                    }
                }
            }
            return true;
        }

        Inspection readLayer(MeshLibrary::Layer& layer, int meshType,
                             const juce::var& value, MissingMesh missingMesh) {
            Inspection result;
            const auto mesh = PresetJson::property(value, "mesh");
            const auto main = mainMesh(mesh, meshType);
            if (value.getDynamicObject() != nullptr && mesh.isVoid() && missingMesh == MissingMesh::RetainDefault) {
                result = { true, true, true, true };
            } else if (value.getDynamicObject() != nullptr && hasMeshShape(main)
                    && hasFiniteNumerics(main) && hasEnvelopeIndices(mesh, meshType)) {
                result.guideReferencesValid = hasValidGuideReferences(main);
                const auto input = result.guideReferencesValid ? mesh : disableInvalidReferences(mesh, meshType);
                result.decoded = layer.mesh->readJSON(input);
                result.topologyComplete = result.decoded
                        && layer.mesh->getNumCubes() == PresetJson::property(main, "cubes").getArray()->size();
                result.safeForGuidePreparation = result.topologyComplete && result.guideReferencesValid
                        && hasGuideCoordinates(main);
            }
            const auto properties = PresetJson::property(value, "properties");
            if (layer.props != nullptr && !properties.isVoid()) {
                (void) layer.props->readJSON(properties);
            }
            layer.safeForGuidePreparation = result.safeForGuidePreparation;
            return result;
        }
    }

    bool isSupportedMeshType(int meshType) {
        return meshType == MeshLibrary::TypeMesh || meshType == MeshLibrary::TypeMesh2D
                || meshType == MeshLibrary::TypeEnvelope;
    }

    MissingMesh missingMeshPolicy(bool requiredMesh) {
        return requiredMesh ? MissingMesh::Read : MissingMesh::RetainDefault;
    }

    bool canMutateLayers(const MeshLibrary::LayerGroup& group) {
        return isSupportedMeshType(group.meshType)
                && (group.availability == MeshLibrary::Availability::Available
                    || PresetJson::property(group.rejectedJSON, "layers").getArray() != nullptr);
    }

    bool remapRejectedGuideReferences(MeshLibrary::Layer& layer, int meshType, int removedIndex) {
        bool changed = false;
        const auto mesh = mainMesh(PresetJson::property(layer.rejectedJSON, "mesh"), meshType);
        const auto cubes = PresetJson::property(mesh, "cubes");
        if (const auto* entries = cubes.getArray()) {
            for (const auto& cube : *entries) {
                const auto guides = PresetJson::property(cube, "guides");
                for (const auto* key : channels) {
                    const auto value = PresetJson::property(guides, key);
                    if (!value.isVoid() && isGuideReference(value)) {
                        const int before = static_cast<int>(value);
                        const int after = MeshLibrary::guideReferenceAfterRemoval(before, removedIndex);
                        if (after != before) {
                            guides.getDynamicObject()->setProperty(key, after);
                            changed = true;
                        }
                    }
                }
            }
        }
        return changed;
    }

    Inspection inspectJSON(MeshLibrary& factory, int meshType, const juce::var& layer, MissingMesh missingMesh) {
        if (!isSupportedMeshType(meshType)) {
            return {};
        }
        ScopedLayer probe(factory, meshType);
        return readLayer(probe.layer, meshType, layer, missingMesh);
    }

    MeshLibrary::LayerGroup readGroupJSON(MeshLibrary& library, const juce::var& value, bool guideGroup) {
        const auto type = PresetJson::property(value, "meshType");
        const bool supported = isInt(type) && isSupportedMeshType(static_cast<int>(type));
        const int fallback = guideGroup ? MeshLibrary::TypeMesh2D : MeshLibrary::TypeMesh;
        const int meshType = supported ? static_cast<int>(type) : fallback;
        MeshLibrary::LayerGroup group(type.isVoid() ? MeshLibrary::TypeMesh : meshType);
        const auto layers = PresetJson::property(value, "layers");
        if (value.getDynamicObject() == nullptr || (!type.isVoid() && !supported) || layers.getArray() == nullptr) {
            group.availability = MeshLibrary::Availability::Quarantined;
            group.rejectedJSON = value.clone();
            if (const auto* entries = layers.getArray()) {
                group.rejectedJSON.getDynamicObject()->setProperty("layers", PresetJson::array());
                for (const auto& layerValue : *entries) {
                    ScopedLayer owner(library, group.meshType);
                    owner.layer.availability = MeshLibrary::Availability::Quarantined;
                    owner.layer.safeForGuidePreparation = false;
                    owner.layer.rejectedJSON = layerValue.clone();
                    group.layers.push_back(owner.layer);
                    owner.layer = {};
                }
            }
            return group;
        }
        appendJSON(library, group, layers, missingMeshPolicy(guideGroup), guideGroup);
        return group;
    }

    juce::var writeGroupJSON(const MeshLibrary::LayerGroup& group) {
        if (group.availability == MeshLibrary::Availability::Quarantined) {
            auto result = group.rejectedJSON.clone();
            if (canMutateLayers(group)) {
                result.getDynamicObject()->setProperty("layers", writeJSON(group));
            }
            return result;
        }
        auto result = PresetJson::object();
        result->setProperty("meshType", group.meshType);
        result->setProperty("layers", writeJSON(group));
        return PresetJson::toVar(result);
    }

    void appendJSON(MeshLibrary& library, MeshLibrary::LayerGroup& group,
                    const juce::var& layers, MissingMesh missingMesh, bool guideGroup) {
        if (const auto* entries = PresetJson::getArray(layers); entries != nullptr && isSupportedMeshType(group.meshType)) {
            for (const auto& layerValue : *entries) {
                ScopedLayer owner(library, group.meshType);
                const auto result = readLayer(owner.layer, group.meshType, layerValue, missingMesh);
                if (!result.decoded || !result.topologyComplete || !result.guideReferencesValid
                        || (guideGroup && !result.safeForGuidePreparation)) {
                    owner.layer.availability = MeshLibrary::Availability::Quarantined;
                    owner.layer.rejectedJSON = layerValue.clone();
                }
                group.layers.push_back(owner.layer);
                owner.layer = {};
            }
        }
    }

    juce::var writeJSON(const MeshLibrary::LayerGroup& group) {
        if (!canMutateLayers(group)) {
            return PresetJson::property(group.rejectedJSON, "layers").clone();
        }
        juce::Array<juce::var> layers;
        for (const auto& layer : group.layers) {
            if (layer.availability == MeshLibrary::Availability::Quarantined) {
                layers.add(layer.rejectedJSON.clone());
                continue;
            }
            auto value = PresetJson::object();
            value->setProperty("mesh", layer.mesh->writeJSON());
            if (layer.props != nullptr) {
                value->setProperty("properties", layer.props->writeJSON());
            }
            layers.add(PresetJson::toVar(value));
        }
        return juce::var(layers);
    }

    void writeXML(const MeshLibrary::Layer& layer, juce::XmlElement& element) {
        if (layer.availability == MeshLibrary::Availability::Quarantined) {
            throw std::runtime_error("Cannot export quarantined JSON mesh input as XML");
        }
        layer.mesh->writeXML(&element);
        if (layer.props != nullptr) {
            layer.props->writeXML(&element);
        }
    }

    juce::var migratePropertiesXML(const juce::XmlElement* element, bool envelope) {
        const juce::XmlElement defaults("Layer");
        const auto& source = element != nullptr ? *element : defaults;
        auto json = PresetJson::object();
        json->setProperty("active", source.getBoolAttribute("active", true));
        json->setProperty("gain", source.getDoubleAttribute("gain", 0.0));
        json->setProperty("range", source.getDoubleAttribute("range", 0.5));
        json->setProperty("mode", source.getIntAttribute("mode", 0));
        json->setProperty("scratchChannel", source.getIntAttribute("scratch-chan", 0));
        json->setProperty("fineTune", source.getDoubleAttribute("fine-tune", 0.0));
        json->setProperty("pan", source.getDoubleAttribute("pan", 0.5));
        if (envelope) {
            json->setProperty("dynamic", source.getBoolAttribute("dynamic", false));
            json->setProperty("tempoSync", source.getBoolAttribute("tempo-sync", false));
            json->setProperty("global", source.getBoolAttribute("global", false));
            json->setProperty("logarithmic", source.getBoolAttribute("logarithmic", false));
            json->setProperty("scale", source.getIntAttribute("scale", 1));
        }
        return PresetJson::toVar(json);
    }
}
