#pragma once

#include <cstdint>
#include <vector>

#include <App/Doc/Document.h>
#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>
#include <Curve/GuideCurveResources.h>

class Mesh;
class MeshLibrary;

class GuideCurveRuntime :
        public SingletonAccessor
    ,   public Savable
    ,   public GuideCurveProvider
    ,   public Document::Listener {
public:
    using Preparation = GuideCurveResources::Preparation;

    explicit GuideCurveRuntime(SingletonRepo* repo);
    ~GuideCurveRuntime() override;

    // Detach before deleting repository collaborators; keep the owner alive for consumers.
    void detach();

    int size() const;
    // Bounded by current admitted slots and prepared ownership, never surplus parameters.
    bool isAvailable(int index) const;
    // Validates references only; never allocates/prepares tables. Null permits unguided meshes.
    static bool referencesAvailable(const Mesh& mesh, const GuideCurveRuntime* guides);
    GuideCurveTableParameters parameters(int index) const;
    void setLevels(int index, double noise, double vertical, double phase);
    bool ensureGuideCount();

    void removeParametersForLayer(int index);
    void prepareAllTables();
    // Rebuild one durable Guide without rebinding the selected authored FX role.
    bool prepareTable(int index);
    void fillPreparedTable(
            int index, Rasterization::SamplerView sampler, int density,
            bool canRasterize, Preparation preparation);
    uint64_t preparationCount() const;
    uint64_t waveformPreparationCount() const;

    void writeXML(juce::XmlElement* element) const override;
    bool readXML(const juce::XmlElement* element) override;
    juce::var writeJSON() const override;
    bool readJSON(const juce::var& object) override;
    void readMissingJSON() override;
    void documentAboutToLoad() override;
    void documentHasLoaded() override;

    void beginAccess() override;
    void endAccess() override;
    // Raw reads and borrowed buffers require caller-owned ScopedAccess during concurrent use.
    float getTableValue(int index, float progress, const NoiseContext& context) override;
    void sampleDownAddNoise(int index, Buffer<float> destination, const NoiseContext& context) override;
    Buffer<Float32> getTable(int index) override;
    // Durable safe mesh density is independent of table readiness and preview preparation.
    int getTableDensity(int index) override;

private:
    struct PreparedMesh {
        const Mesh* mesh {};
        uint64_t mutationStamp {};
    };

    bool isLayerSafe(int index) const;
    bool hasPreparedTable(int index) const;
    void markPrepared(int index);
    void finishSectionRead();

    bool loading {};
    bool sectionHandled {};
    uint64_t preparedGeneration {};
    std::vector<PreparedMesh> preparedMeshes;

    // Recursive for render entry points and commands that delegate to other commands.
    mutable juce::CriticalSection resourceMutex;
    GuideCurveResources resources;

    MeshLibrary& meshLibrary;
    Document* document;
};
