#include "GuideCurveResources.h"

#include "GuideCurveMesh.h"
#include "../App/Doc/PresetJson.h"
#include "Mesh/Mesh.h"

GuideCurveResources::GuideCurveResources() :
        constMemory     (tableSize * 2)
    ,   dynMemory       (tableSize * 4)
    ,   rasterizer      (nullptr, "GuideCurveResources") {
    noiseArray = constMemory.place(tableSize);
    GuideCurveTableDsp::initializeNoise(noiseArray);
    phaseMoveBuffer = constMemory.place(tableSize);
    tables.emplace_back();
    setBuffers();
}

GuideCurveTableParameters& GuideCurveResources::parameters(int index) {
    jassert(juce::isPositiveAndBelow(index, size()));
    return tables[(size_t) index].parameters;
}

const GuideCurveTableParameters& GuideCurveResources::parameters(int index) const {
    jassert(juce::isPositiveAndBelow(index, size()));
    return tables[(size_t) index].parameters;
}

bool GuideCurveResources::ensureCount(int count) {
    const bool changed = size() < count;
    while (size() < count) {
        Table table;
        table.parameters.seed = GuideCurveTableDsp::stableSeed(size());
        tables.push_back(table);
    }
    return changed;
}

void GuideCurveResources::remove(int index) {
    if (juce::isPositiveAndBelow(index, size())) {
        tables.erase(tables.begin() + index);
    }
}

bool GuideCurveResources::setBuffers() {
    const bool changed = dynMemory.ensureSize(size() * tableSize);
    for (auto& table : tables) {
        table.samples = dynMemory.place(tableSize);
    }
    return changed;
}

void GuideCurveResources::prepareTable(int index, Mesh* mesh, Preparation preparation) {
    if (!juce::isPositiveAndBelow(index, size())) {
        return;
    }

    rasterizer.cleanUp();
    rasterizer.setMesh(mesh);
    rasterizer.performUpdate(Update);
    ++waveformPreparations;
    fillPreparedTable(index, rasterizer.sampler(), mesh == nullptr ? 0 : mesh->getNumVerts(),
                      rasterizer.canRasterizeWaveform(), preparation);
}

void GuideCurveResources::fillPreparedTable(
        int index, Rasterization::SamplerView sampler, int density,
        bool canRasterize, Preparation preparation) {
    if (!juce::isPositiveAndBelow(index, size())) {
        return;
    }

    auto& table = tables[(size_t) index];
    jassert(table.samples.size() == tableSize);
    table.density = density;
    ++preparations;

    if (preparation == Preparation::Single && !canRasterize) {
        table.samples.set(0.5f);
        return;
    }

    // The legacy app constant was double-valued before rounding this interval to float.
    const float interval = (1.f - 2. * GuideCurveMesh::padding) / float(tableSize - 1);
    sampler.sampleWithInterval(table.samples, interval, (float) GuideCurveMesh::padding);
    table.samples.add(-0.5f);
}

void GuideCurveResources::copyParametersFrom(const GuideCurveResources& source) {
    if (this == &source) {
        return;
    }

    tables.clear();
    tables.reserve((size_t) source.size());
    for (const auto& sourceTable : source.tables) {
        Table table;
        table.parameters = sourceTable.parameters;
        tables.push_back(table);
    }
}

bool GuideCurveResources::readJSON(const juce::var& object, int meshCount) {
    const auto* guides = PresetJson::getArray(PresetJson::property(object, "guides"));
    tables.clear();

    if (guides != nullptr) {
        for (const auto& guide : *guides) {
            if (size() >= meshCount) {
                break;
            }

            Table table;
            table.parameters.noiseLevel = PresetJson::doubleProperty(guide, "noiseLevel", 0);
            table.parameters.verticalOffsetLevel = PresetJson::doubleProperty(guide, "offsetLevel", 0);
            table.parameters.phaseOffsetLevel = PresetJson::doubleProperty(guide, "phaseLevel", 0);
            table.parameters.seed = PresetJson::intProperty(guide, "noiseSeed", -1);
            if (table.parameters.seed == -1) {
                table.parameters.seed = GuideCurveTableDsp::stableSeed(size());
            }
            tables.push_back(table);
        }
    }

    ensureCount(meshCount);
    return true;
}

bool GuideCurveResources::readXML(const juce::XmlElement* element, int meshCount) {
    const auto* guides = element == nullptr ? nullptr : element->getChildByName("GuideCurveProps");
    if (guides == nullptr && element != nullptr) {
        guides = element->getChildByName("DeformerProps");
    }
    tables.clear();

    if (guides != nullptr) {
        for (const auto* guide : guides->getChildWithTagNameIterator("Properties")) {
            if (size() >= meshCount) {
                break;
            }

            Table table;
            table.parameters.noiseLevel = guide->getDoubleAttribute("noiseLevel", 0);
            table.parameters.verticalOffsetLevel = guide->getDoubleAttribute("offsetLevel", 0);
            table.parameters.phaseOffsetLevel = guide->getDoubleAttribute("phaseLevel", 0);
            table.parameters.seed = guide->getIntAttribute("noiseSeed", -1);
            if (table.parameters.seed == -1) {
                table.parameters.seed = GuideCurveTableDsp::stableSeed(size());
            }
            tables.push_back(table);
        }
    }

    ensureCount(meshCount);
    return true;
}

juce::var GuideCurveResources::writeJSON() const {
    auto json = PresetJson::object();
    juce::Array<juce::var> guides;
    for (const auto& table : tables) {
        const auto& parameters = table.parameters;
        auto guide = PresetJson::object();
        guide->setProperty("noiseLevel", parameters.noiseLevel);
        guide->setProperty("offsetLevel", parameters.verticalOffsetLevel);
        guide->setProperty("phaseLevel", parameters.phaseOffsetLevel);
        guide->setProperty("noiseSeed", parameters.seed);
        guides.add(PresetJson::toVar(guide));
    }
    json->setProperty("guides", juce::var(guides));
    return PresetJson::toVar(json);
}

void GuideCurveResources::writeXML(juce::XmlElement* element) const {
    auto* guides = new juce::XmlElement("GuideCurveProps");
    for (const auto& table : tables) {
        const auto& parameters = table.parameters;
        auto* guide = new juce::XmlElement("Properties");
        guide->setAttribute("noiseLevel", parameters.noiseLevel);
        guide->setAttribute("offsetLevel", parameters.verticalOffsetLevel);
        guide->setAttribute("phaseLevel", parameters.phaseOffsetLevel);
        guide->setAttribute("noiseSeed", parameters.seed);
        guides->addChildElement(guide);
    }
    element->addChildElement(guides);
}

float GuideCurveResources::getTableValue(int index, float progress, const NoiseContext& context) {
    if (!juce::isPositiveAndBelow(index, size())) {
        return 0;
    }

    const auto& table = tables[(size_t) index];
    return GuideCurveTableDsp::tableValue(
            table.samples, noiseArray, table.parameters, progress, context);
}

void GuideCurveResources::sampleDownAddNoise(
        int index, Buffer<float> destination, const NoiseContext& context) {
    if (!juce::isPositiveAndBelow(index, size())) {
        destination.zero();
        return;
    }

    const auto& table = tables[(size_t) index];
    GuideCurveTableDsp::sampleDownAddNoise(
            table.samples, noiseArray, phaseMoveBuffer, table.parameters, destination, context);
}

Buffer<Float32> GuideCurveResources::getTable(int index) {
    return juce::isPositiveAndBelow(index, size()) ? tables[(size_t) index].samples : Buffer<Float32>();
}

int GuideCurveResources::getTableDensity(int index) {
    return juce::isPositiveAndBelow(index, size()) ? tables[(size_t) index].density : 0;
}
