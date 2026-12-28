#pragma once

#include <cstdint>
#include <vector>

#include "JuceHeader.h"
#include "GuideCurveTableDsp.h"
#include "../Array/ScopedAlloc.h"
#include "Rasterization/Rasterizer/FXRasterizer.h"

class Mesh;

// Preparation, parameter edits and provider scratch consumption must be externally serialized.
class GuideCurveResources : public GuideCurveProvider {
public:
    enum class Preparation { Bulk, Single };

    GuideCurveResources();

    int size() const { return (int) tables.size(); }
    GuideCurveTableParameters& parameters(int index);
    const GuideCurveTableParameters& parameters(int index) const;
    // Appends parameter entries only; bind storage with setBuffers before preparation.
    bool ensureCount(int count);
    void remove(int index);
    bool setBuffers();
    void prepareTable(int index, Mesh* mesh, Preparation preparation);
    // Reuses a caller-owned waveform; does not bake or retain the sampler.
    void fillPreparedTable(int index, Rasterization::SamplerView sampler, int density,
                           bool canRasterize, Preparation preparation);
    uint64_t preparationCount() const { return preparations; }
    // Counts only this owner's FX bakes, not caller-provided waveforms.
    uint64_t waveformPreparationCount() const { return waveformPreparations; }

    // Copies all persisted entries, not tables, density, noise or scratch state.
    void copyParametersFrom(const GuideCurveResources& source);

    // Codecs replace an explicit section; absent-section carry is a caller decision.
    bool readJSON(const juce::var& object, int meshCount);
    bool readXML(const juce::XmlElement* element, int meshCount);
    juce::var writeJSON() const;
    void writeXML(juce::XmlElement* element) const;

    float getTableValue(int index, float progress, const NoiseContext& context) override;
    void sampleDownAddNoise(int index, Buffer<float> destination, const NoiseContext& context) override;
    Buffer<Float32> getTable(int index) override;
    // Cached source density for owned prepared resources, not live legacy layer state.
    int getTableDensity(int index) override;

private:
    struct Table {
        GuideCurveTableParameters parameters;
        Buffer<Float32> samples;
        int density {};
    };

    uint64_t preparations {};
    uint64_t waveformPreparations {};

    ScopedAlloc<Float32> constMemory;
    ScopedAlloc<Float32> dynMemory;
    Buffer<float> noiseArray;
    Buffer<float> phaseMoveBuffer;
    std::vector<Table> tables;
    FXRasterizer rasterizer;
};
