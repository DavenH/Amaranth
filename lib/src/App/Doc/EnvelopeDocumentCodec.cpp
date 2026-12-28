#include "EnvelopeDocumentCodec.h"

#include "MeshLayerCodec.h"
#include "PresetJson.h"

namespace EnvelopeDocumentCodec {
    namespace {
        struct Mapping {
            const char* xmlTag;
            const char* jsonKey;
            const char* currentIndex;
        };

        constexpr Mapping mappings[] {
            { "VolumeProps", "volume", "volumeCurrentIndex" },
            { "PitchProps", "pitch", "pitchCurrentIndex" },
            { "ScratchProps", "scratch", "scratchCurrentIndex" },
            { "WavePitchProps", "wavePitch", "wavePitchCurrentIndex" }
        };

        void clearLayers(MeshLibrary& library, MeshLibrary::LayerGroup& group) {
            for (auto& layer : group.layers) {
                library.destroyLayer(layer, false);
            }
            group.layers.clear();
        }

        void finishGroup(MeshLibrary& library, MeshLibrary::LayerGroup& group, int current) {
            if (group.layers.empty()) {
                group.layers.push_back(library.instantiateLayer(nullptr, group.meshType));
            }
            group.current = juce::jlimit(0, juce::jmax(0, group.size() - 1), current);
        }

        void restoreJSONGroup(MeshLibrary& library, int id, const juce::var& value) {
            if (PresetJson::getObject(value) == nullptr) {
                return;
            }
            auto& group = library.getLayerGroup(id);
            const int current = PresetJson::intProperty(value, "currentLayer", group.current);
            clearLayers(library, group);
            MeshLayerCodec::appendJSON(library, group, PresetJson::property(value, "layers"),
                                      MeshLayerCodec::MissingMesh::RetainDefault);
            finishGroup(library, group, current);
        }

        void overlayLegacyProperties(const juce::var& layer, const juce::XmlElement& element) {
            auto* properties = PresetJson::property(layer, "properties").getDynamicObject();
            if (properties == nullptr) {
                return;
            }
            for (const char* name : { "active", "dynamic", "global" }) {
                if (element.hasAttribute(name)) {
                    properties->setProperty(name, element.getBoolAttribute(name));
                }
            }
            if (element.hasAttribute("sync")) {
                properties->setProperty("tempoSync", element.getBoolAttribute("sync"));
            } else if (element.hasAttribute("tempo-sync")) {
                properties->setProperty("tempoSync", element.getBoolAttribute("tempo-sync"));
            }
            if (element.hasAttribute("log")) {
                properties->setProperty("logarithmic", element.getBoolAttribute("log"));
            } else if (element.hasAttribute("logarithmic")) {
                properties->setProperty("logarithmic", element.getBoolAttribute("logarithmic"));
            }
            if (element.hasAttribute("scale")) {
                properties->setProperty("scale", element.getIntAttribute("scale"));
            }
        }

        juce::var legacyLayers(const juce::var& meshGroup, const juce::XmlElement& properties,
                               const Mapping& mapping) {
            juce::Array<juce::var> result;
            juce::Array<juce::XmlElement*> overrides;
            for (auto* element : properties.getChildWithTagNameIterator(mapping.xmlTag)) {
                overrides.add(element);
            }
            const auto layersValue = PresetJson::property(meshGroup, "layers");
            if (const auto* layers = layersValue.getArray()) {
                for (int index = 0; index < layers->size(); ++index) {
                    const auto layer = layers->getReference(index);
                    if (juce::isPositiveAndBelow(index, overrides.size())) {
                        // The historical join also updates meshLibrary's shared layer objects.
                        overlayLegacyProperties(layer, *overrides.getUnchecked(index));
                    }
                    result.add(layer);
                }
            }
            return juce::var(result);
        }

        juce::var migratedSection(const juce::XmlElement& properties, const GroupIds& ids,
                                  const PresetJson::Object& groups) {
            auto json = PresetJson::object();
            json->setProperty("currentGroup", properties.getIntAttribute("currentEnvGroup", ids[0]));
            json->setProperty("groups", PresetJson::toVar(groups));
            return PresetJson::toVar(json);
        }
    }

    MeshLayerCodec::Inspection inspectJSON(MeshLibrary& factory, const juce::var& value) {
        MeshLayerCodec::Inspection result { true, true, true, true };
        if (value.isVoid()) {
            return result;
        }
        const auto groups = PresetJson::property(value, "groups");
        if (value.getDynamicObject() == nullptr || groups.getDynamicObject() == nullptr) {
            return {};
        }
        for (const auto& mapping : mappings) {
            const auto group = PresetJson::property(groups, mapping.jsonKey);
            if (group.getDynamicObject() == nullptr) {
                continue;
            }
            const auto layers = PresetJson::property(group, "layers");
            if (const auto* entries = layers.getArray()) {
                for (const auto& layer : *entries) {
                    const auto inspected = MeshLayerCodec::inspectJSON(factory, MeshLibrary::TypeEnvelope,
                            layer, MeshLayerCodec::MissingMesh::RetainDefault);
                    result.decoded = result.decoded && inspected.decoded;
                    result.topologyComplete = result.topologyComplete && inspected.topologyComplete;
                    result.safeForGuidePreparation = result.safeForGuidePreparation && inspected.safeForGuidePreparation;
                    result.guideReferencesValid = result.guideReferencesValid && inspected.guideReferencesValid;
                }
            }
        }
        return result;
    }

    juce::var writeJSON(MeshLibrary& library, const GroupIds& ids, int currentGroup) {
        const juce::ScopedLock lock(library.getLock());
        auto json = PresetJson::object();
        auto groups = PresetJson::object();
        json->setProperty("currentGroup", currentGroup);
        for (size_t index = 0; index < ids.size(); ++index) {
            const auto& group = library.getLayerGroup(ids[index]);
            auto value = PresetJson::object();
            value->setProperty("currentLayer", group.current);
            value->setProperty("layers", MeshLayerCodec::writeJSON(group));
            groups->setProperty(mappings[index].jsonKey, PresetJson::toVar(value));
        }
        json->setProperty("groups", PresetJson::toVar(groups));
        return PresetJson::toVar(json);
    }

    bool readJSON(MeshLibrary& library, const GroupIds& ids, int& currentGroup, const juce::var& value) {
        const auto groups = PresetJson::property(value, "groups");
        if (PresetJson::getObject(value) == nullptr || PresetJson::getObject(groups) == nullptr) {
            return false;
        }
        const juce::ScopedLock lock(library.getLock());
        for (size_t index = 0; index < ids.size(); ++index) {
            restoreJSONGroup(library, ids[index], PresetJson::property(groups, mappings[index].jsonKey));
        }
        currentGroup = PresetJson::intProperty(value, "currentGroup", currentGroup);
        return true;
    }

    void writeXML(MeshLibrary& library, const GroupIds& ids, int currentGroup, juce::XmlElement& element) {
        const juce::ScopedLock lock(library.getLock());
        auto properties = std::make_unique<juce::XmlElement>("EnvelopeProps");
        properties->setAttribute("currentEnvGroup", currentGroup);
        for (size_t index = 0; index < ids.size(); ++index) {
            const auto& group = library.getLayerGroup(ids[index]);
            properties->setAttribute(mappings[index].currentIndex, group.current);
            for (const auto& layer : group.layers) {
                auto* child = properties->createNewChildElement(mappings[index].xmlTag);
                MeshLayerCodec::writeXML(layer, *child);
            }
        }
        element.addChildElement(properties.release());
    }

    bool readXML(MeshLibrary& library, const GroupIds& ids, int& currentGroup, const juce::XmlElement& element) {
        const auto* properties = element.getChildByName("EnvelopeProps");
        if (properties == nullptr) {
            return false;
        }
        const juce::ScopedLock lock(library.getLock());
        for (size_t index = 0; index < ids.size(); ++index) {
            auto& group = library.getLayerGroup(ids[index]);
            clearLayers(library, group);
            for (auto* child : properties->getChildWithTagNameIterator(mappings[index].xmlTag)) {
                group.layers.push_back(library.instantiateLayer(child, group.meshType));
            }
            finishGroup(library, group, properties->getIntAttribute(mappings[index].currentIndex, 0));
        }
        currentGroup = properties->getIntAttribute("currentEnvGroup", currentGroup);
        return true;
    }

    juce::var migrateMeshXML(const juce::XmlElement* wrapper, MeshXmlDecoder decodeMesh) {
        const auto* mesh = wrapper == nullptr ? nullptr : wrapper->getChildByName("EnvelopeMesh");
        if (mesh == nullptr) {
            return {};
        }
        auto json = PresetJson::object();
        juce::Array<juce::var> loops, sustains;
        json->setProperty("name", mesh->getStringAttribute("name", "Mesh"));
        json->setProperty("mainMesh", decodeMesh(mesh->getChildByName("MainMesh")));
        if (const auto* indices = mesh->getChildByName("LoopIndices")) {
            for (const auto* index : indices->getChildWithTagNameIterator("LoopIndex")) {
                loops.add(index->getIntAttribute("index", -1));
            }
        } else if (const int index = mesh->getIntAttribute("sustainIndex", -1); index >= 0) {
            loops.add(index);
        }
        if (const auto* indices = mesh->getChildByName("SustIndices")) {
            for (const auto* index : indices->getChildWithTagNameIterator("SustIndex")) {
                sustains.add(index->getIntAttribute("index", -1));
            }
        } else if (const int index = mesh->getIntAttribute("sustainIndex2", -1); index >= 0) {
            sustains.add(index);
        }
        json->setProperty("loopIndices", juce::var(loops));
        json->setProperty("sustainIndices", juce::var(sustains));
        return PresetJson::toVar(json);
    }

    juce::var migrateCurrentXML(const juce::XmlElement* preset, const GroupIds& ids, MeshXmlDecoder decodeMesh) {
        const auto* properties = preset == nullptr ? nullptr : preset->getChildByName("EnvelopeProps");
        if (properties == nullptr) {
            return {};
        }
        auto groups = PresetJson::object();
        for (const auto& mapping : mappings) {
            auto group = PresetJson::object();
            juce::Array<juce::var> layers;
            group->setProperty("currentLayer", properties->getIntAttribute(mapping.currentIndex, 0));
            for (const auto* element : properties->getChildWithTagNameIterator(mapping.xmlTag)) {
                auto layer = PresetJson::object();
                layer->setProperty("mesh", migrateMeshXML(element, decodeMesh));
                layer->setProperty("properties", MeshLayerCodec::migratePropertiesXML(element, true));
                layers.add(PresetJson::toVar(layer));
            }
            group->setProperty("layers", juce::var(layers));
            groups->setProperty(mapping.jsonKey, PresetJson::toVar(group));
        }
        return migratedSection(*properties, ids, groups);
    }

    juce::var migrateLegacyXML(const juce::XmlElement* preset, const GroupIds& ids, const juce::var& library) {
        const auto* properties = preset == nullptr ? nullptr : preset->getChildByName("EnvelopeProps");
        const auto groupsValue = PresetJson::property(library, "groups");
        const auto* meshGroups = groupsValue.getArray();
        if (properties == nullptr || meshGroups == nullptr) {
            return {};
        }
        auto groups = PresetJson::object();
        for (size_t index = 0; index < ids.size(); ++index) {
            const auto& mapping = mappings[index];
            auto group = PresetJson::object();
            const auto meshGroup = juce::isPositiveAndBelow(ids[index], meshGroups->size())
                    ? meshGroups->getReference(ids[index]) : juce::var();
            group->setProperty("currentLayer", properties->getIntAttribute(mapping.currentIndex, 0));
            group->setProperty("layers", legacyLayers(meshGroup, *properties, mapping));
            groups->setProperty(mapping.jsonKey, PresetJson::toVar(group));
        }
        return migratedSection(*properties, ids, groups);
    }
}
