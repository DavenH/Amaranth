#pragma once

#include "../MeshLibrary.h"

namespace MeshLayerCodec {
    enum class MissingMesh { Read, RetainDefault };

    struct Inspection {
        bool decoded {};
        bool topologyComplete {};
        bool safeForGuidePreparation {};
        bool guideReferencesValid {};
    };

    bool isSupportedMeshType(int meshType);
    MissingMesh missingMeshPolicy(bool requiredMesh);
    bool canMutateLayers(const MeshLibrary::LayerGroup& group);
    bool remapRejectedGuideReferences(MeshLibrary::Layer& layer, int meshType, int removedIndex);
    // Detached factory probe; never registers, publishes, migrates or prepares resources.
    // decoded includes structural/numeric admission (or an explicit retained factory default).
    // topologyComplete compares actual/submitted cubes; empty meshes are complete and safe.
    // safeForGuidePreparation additionally requires finite phase/amp/weight and valid raw refs.
    // guideReferencesValid checks raw integer range [-1, char max], not target-slot existence.
    // Invalid channels decode disabled geometry but remain invalid/quarantined, never narrowed.
    Inspection inspectJSON(MeshLibrary& factory, int meshType, const juce::var& layer, MissingMesh missingMesh);

    // Base non-guide meshes retain missing/null factory defaults; guide slots require encoded meshes.
    MeshLibrary::LayerGroup readGroupJSON(MeshLibrary& library, const juce::var& value, bool guideGroup);
    juce::var writeGroupJSON(const MeshLibrary::LayerGroup& group);
    void appendJSON(MeshLibrary& library, MeshLibrary::LayerGroup& group,
                    const juce::var& layers, MissingMesh missingMesh, bool guideGroup = false);
    juce::var writeJSON(const MeshLibrary::LayerGroup& group);
    void writeXML(const MeshLibrary::Layer& layer, juce::XmlElement& element);
    juce::var migratePropertiesXML(const juce::XmlElement* element, bool envelope);
}
