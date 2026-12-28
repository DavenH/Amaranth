#pragma once

#include <array>

#include "JuceHeader.h"
#include "MeshLayerCodec.h"

class MeshLibrary;

namespace EnvelopeDocumentCodec {
    using GroupIds = std::array<int, 4>;
    using MeshXmlDecoder = juce::var (*)(const juce::XmlElement*);

    // Uses this codec's named envelope traversal and typed factory, not live group contents.
    // An absent section, skipped non-object group and missing/non-array layers retain read semantics.
    MeshLayerCodec::Inspection inspectJSON(MeshLibrary& factory, const juce::var& value);
    juce::var writeJSON(MeshLibrary& library, const GroupIds& ids, int currentGroup);
    bool readJSON(MeshLibrary& library, const GroupIds& ids, int& currentGroup, const juce::var& value);
    void writeXML(MeshLibrary& library, const GroupIds& ids, int currentGroup, juce::XmlElement& element);
    bool readXML(MeshLibrary& library, const GroupIds& ids, int& currentGroup, const juce::XmlElement& element);

    // Migration preserves XML's double precision; it does not materialize meshes or render.
    juce::var migrateMeshXML(const juce::XmlElement* wrapper, MeshXmlDecoder decodeMesh);
    juce::var migrateCurrentXML(const juce::XmlElement* preset, const GroupIds& ids, MeshXmlDecoder decodeMesh);
    juce::var migrateLegacyXML(const juce::XmlElement* preset, const GroupIds& ids, const juce::var& library);
}
