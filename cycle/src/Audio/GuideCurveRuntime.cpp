#include <utility>

#include "GuideCurveRuntime.h"

#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/Mesh/Mesh.h>

#include "../App/CycleLayerGroups.h"

GuideCurveRuntime::GuideCurveRuntime(SingletonRepo* repo) :
        SingletonAccessor(repo, "GuideCurveRuntime")
    ,   meshLibrary      (repo->get<MeshLibrary>("MeshLibrary"))
    ,   document         (&repo->get<Document>("Document")) {
    document->addListener(this);
}

GuideCurveRuntime::~GuideCurveRuntime() {
    detach();
}

void GuideCurveRuntime::detach() {
    const juce::ScopedLock lock(resourceMutex);
    if (document != nullptr) {
        document->removeListener(this);
        document = nullptr;
    }
    preparedMeshes.clear();
}

int GuideCurveRuntime::size() const {
    const juce::ScopedLock lock(resourceMutex);
    return resources.size();
}

bool GuideCurveRuntime::isLayerSafe(int index) const {
    const auto& guides = meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve);
    if (guides.availability != MeshLibrary::Availability::Available
            || !juce::isPositiveAndBelow(index, guides.size())) {
        return false;
    }
    const auto& layer = guides.layers[static_cast<size_t>(index)];
    return layer.availability == MeshLibrary::Availability::Available
            && layer.safeForGuidePreparation && layer.mesh != nullptr;
}

bool GuideCurveRuntime::hasPreparedTable(int index) const {
    if (document == nullptr || loading) {
        return false;
    }
    const auto& guides = meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve);
    return preparedGeneration == meshLibrary.getLoadGeneration()
            && juce::isPositiveAndBelow(index, resources.size())
            && juce::isPositiveAndBelow(index, static_cast<int>(preparedMeshes.size()))
            && isLayerSafe(index)
            && preparedMeshes[static_cast<size_t>(index)].mutationStamp == guides.layers[static_cast<size_t>(index)].mutationStamp
            && preparedMeshes[static_cast<size_t>(index)].mesh == guides.layers[static_cast<size_t>(index)].mesh;
}

bool GuideCurveRuntime::isAvailable(int index) const {
    const juce::ScopedLock lock(resourceMutex);
    return hasPreparedTable(index);
}

bool GuideCurveRuntime::referencesAvailable(const Mesh& mesh, const GuideCurveRuntime* guides) {
    for (const auto* cube : mesh.getCubes()) {
        if (cube == nullptr) {
            return false;
        }
        for (const auto channel : cube->guideCurveChans) {
            if (channel >= 0 && (guides == nullptr || !guides->isAvailable(channel))) {
                return false;
            }
        }
    }
    return true;
}

void GuideCurveRuntime::markPrepared(int index) {
    const auto& guides = meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve);
    if (preparedGeneration != meshLibrary.getLoadGeneration()) {
        preparedMeshes.clear();
        preparedGeneration = meshLibrary.getLoadGeneration();
    }
    preparedMeshes.resize(static_cast<size_t>(guides.size()));
    const auto& layer = guides.layers[static_cast<size_t>(index)];
    preparedMeshes[static_cast<size_t>(index)] = { layer.mesh, layer.mutationStamp };
}

GuideCurveTableParameters GuideCurveRuntime::parameters(int index) const {
    const juce::ScopedLock lock(resourceMutex);
    return juce::isPositiveAndBelow(index, resources.size())
            ? resources.parameters(index)
            : GuideCurveTableParameters {};
}

void GuideCurveRuntime::setLevels(int index, double noise, double vertical, double phase) {
    const juce::ScopedLock lock(resourceMutex);
    if (!juce::isPositiveAndBelow(index, resources.size())) {
        return;
    }

    auto& parameters = resources.parameters(index);
    parameters.noiseLevel = noise;
    parameters.verticalOffsetLevel = vertical;
    parameters.phaseOffsetLevel = phase;
}

bool GuideCurveRuntime::ensureGuideCount() {
    const juce::ScopedLock lock(resourceMutex);
    const bool changed = resources.ensureCount(meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve).size());
    if (changed) {
        resources.setBuffers();
        preparedMeshes.clear();
    }
    return changed;
}


void GuideCurveRuntime::removeParametersForLayer(int index) {
    const juce::ScopedLock lock(resourceMutex);
    if (!meshLibrary.canMutateLayers(LayerGroups::GroupGuideCurve)) {
        return;
    }
    if (index > 0) {
        resources.remove(index);
    }
    resources.setBuffers();
    preparedMeshes.clear();
}

void GuideCurveRuntime::prepareAllTables() {
    const juce::ScopedLock lock(resourceMutex);
    if (!ensureGuideCount()) {
        resources.setBuffers();
    }

    preparedMeshes.clear();
    const auto& guides = meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve);
    for (int index = 0; index < guides.size(); ++index) {
        if (isLayerSafe(index)) {
            resources.prepareTable(index, guides.layers[static_cast<size_t>(index)].mesh, Preparation::Bulk);
            markPrepared(index);
        }
    }
}

bool GuideCurveRuntime::prepareTable(int index) {
    const juce::ScopedLock lock(resourceMutex);
    if (!isLayerSafe(index) || !juce::isPositiveAndBelow(index, resources.size())) {
        return false;
    }
    resources.prepareTable(index, meshLibrary.getMesh(LayerGroups::GroupGuideCurve, index), Preparation::Single);
    markPrepared(index);
    return true;
}

void GuideCurveRuntime::fillPreparedTable(
        int index, Rasterization::SamplerView sampler, int density,
        bool canRasterize, Preparation preparation) {
    const juce::ScopedLock lock(resourceMutex);
    if (!isLayerSafe(index) || !juce::isPositiveAndBelow(index, resources.size())) {
        return;
    }
    resources.fillPreparedTable(index, std::move(sampler), density, canRasterize, preparation);
    markPrepared(index);
}

uint64_t GuideCurveRuntime::preparationCount() const {
    const juce::ScopedLock lock(resourceMutex);
    return resources.preparationCount();
}

uint64_t GuideCurveRuntime::waveformPreparationCount() const {
    const juce::ScopedLock lock(resourceMutex);
    return resources.waveformPreparationCount();
}

void GuideCurveRuntime::writeXML(juce::XmlElement* element) const {
    const juce::ScopedLock lock(resourceMutex);
    resources.writeXML(element);
}

bool GuideCurveRuntime::readXML(const juce::XmlElement* element) {
    const juce::ScopedLock lock(resourceMutex);
    const bool decoded = resources.readXML(element, meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve).size());
    finishSectionRead();
    return decoded;
}

juce::var GuideCurveRuntime::writeJSON() const {
    const juce::ScopedLock lock(resourceMutex);
    return resources.writeJSON();
}

bool GuideCurveRuntime::readJSON(const juce::var& object) {
    const juce::ScopedLock lock(resourceMutex);
    const bool decoded = resources.readJSON(object, meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve).size());
    finishSectionRead();
    return decoded;
}

void GuideCurveRuntime::readMissingJSON() {
    const juce::ScopedLock lock(resourceMutex);
    finishSectionRead();
}

void GuideCurveRuntime::finishSectionRead() {
    if (loading) {
        sectionHandled = true;
        return;
    }
    prepareAllTables();
}

void GuideCurveRuntime::documentAboutToLoad() {
    const juce::ScopedLock lock(resourceMutex);
    loading = true;
    sectionHandled = false;
    preparedMeshes.clear();
}

void GuideCurveRuntime::documentHasLoaded() {
    const juce::ScopedLock lock(resourceMutex);
    const bool shouldPrepare = loading && sectionHandled;
    loading = false;
    sectionHandled = false;
    if (!shouldPrepare) {
        return;
    }

    const auto& guides = meshLibrary.getLayerGroup(LayerGroups::GroupGuideCurve);
    for (int index = 0; index < guides.size(); ++index) {
        if (isLayerSafe(index)) {
            GuideCurveMesh::migrateLegacyPaddingIfNeeded(guides.layers[static_cast<size_t>(index)].mesh);
        }
    }
    prepareAllTables();
}

void GuideCurveRuntime::beginAccess() {
    resourceMutex.enter();
}

void GuideCurveRuntime::endAccess() {
    resourceMutex.exit();
}

float GuideCurveRuntime::getTableValue(int index, float progress, const NoiseContext& context) {
    return hasPreparedTable(index) ? resources.getTableValue(index, progress, context) : 0.f;
}

void GuideCurveRuntime::sampleDownAddNoise(
        int index, Buffer<float> destination, const NoiseContext& context) {
    if (hasPreparedTable(index)) {
        resources.sampleDownAddNoise(index, destination, context);
    } else {
        destination.zero();
    }
}

Buffer<Float32> GuideCurveRuntime::getTable(int index) {
    return hasPreparedTable(index) ? resources.getTable(index) : Buffer<Float32>();
}

int GuideCurveRuntime::getTableDensity(int index) {
    return document != nullptr && isLayerSafe(index)
            ? meshLibrary.getMesh(LayerGroups::GroupGuideCurve, index)->getNumVerts() : 0;
}
