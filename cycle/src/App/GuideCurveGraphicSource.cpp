#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "GuideCurveGraphicSource.h"
#include "CycleLayerGroups.h"
#include "../Audio/GuideCurveRuntime.h"
#include "../Util/CycleEnums.h"

namespace {
    constexpr int group = LayerGroups::GroupGuideCurve;
}

GuideCurveGraphicSource::GuideCurveGraphicSource(SingletonRepo* repo, juce::CriticalSection& audioGate) :
        SingletonAccessor (repo, "GuideCurveGraphicSource")
    ,   library           (repo->get<MeshLibrary>("MeshLibrary"))
    ,   guides            (repo->get<GuideCurveRuntime>("GuideCurveRuntime"))
    ,   settings          (repo->get<Settings>("Settings"))
    ,   audioGate         (audioGate)
    ,   selected          (repo, "GuideCurveRasterizer") {
    selected.setDims(Dimensions(Vertex::Phase, Vertex::Amp));
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::metadata() const {
    Publication result;
    result.target = library.currentLayerTarget(group);
    result.drawScales = settings.getGlobalSettingValue(AppSettings::DrawScales) != 0;
    if (result.target.group < 0 || !juce::isPositiveAndBelow(result.target.layer, guides.size())) {
        result.status = Status::SourceUnavailable;
        return result;
    }
    result.levels = guides.parameters(result.target.layer);
    const auto& layers = library.getLayerGroup(group);
    const auto& layer = layers.layers[static_cast<std::size_t>(result.target.layer)];
    if (layers.availability != MeshLibrary::Availability::Available
            || layer.availability != MeshLibrary::Availability::Available || !layer.safeForGuidePreparation) {
        result.status = Status::SourceUnavailable;
    } else {
        result.status = library.getEffectiveMesh(group) == nullptr ? Status::MissingMesh : Status::Ready;
    }
    return result;
}

bool GuideCurveGraphicSource::admitted(const Publication& publication) const {
    return publication.status == Status::Ready || publication.status == Status::Empty;
}

bool GuideCurveGraphicSource::hasCurrentBinding() const {
    return library.isCurrentLayerTarget(boundTarget) && boundMesh == library.getEffectiveMesh(group);
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::inspectCurrent() const {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const GuideCurveProvider::ScopedAccess access(&guides);
    return metadata();
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::preparedCurrent() const {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const juce::ScopedLock render(renderGate);
    const GuideCurveProvider::ScopedAccess access(&guides);
    auto result = metadata();
    if (admitted(result)) {
        if (!hasCurrentBinding()) {
            result.status = Status::SourceUnavailable;
            return result;
        }
        result.snapshot = selected.snapshotView();
        result.status = result.snapshot.isSampleable() ? Status::Ready : Status::Empty;
    }
    return result;
}

void GuideCurveGraphicSource::bind(Mesh* mesh, const MeshLibrary::LayerTarget& target) {
    selected.cleanUp();
    selected.setMesh(mesh);
    boundMesh = mesh;
    boundTarget = target;
    ++work.bindings;
}

void GuideCurveGraphicSource::update(Publication& publication) {
    selected.performUpdate(Update);
    ++work.authoredUpdates;
    publication.snapshot = selected.snapshotView();
    publication.status = publication.snapshot.isSampleable() ? Status::Ready : Status::Empty;
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::prepare(bool durable) {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const juce::ScopedLock render(renderGate);
    const GuideCurveProvider::ScopedAccess access(&guides);
    auto result = metadata();
    auto* mesh = admitted(result) ? (durable ? library.getCurrentMesh(group) : library.getEffectiveMesh(group)) : nullptr;
    bind(mesh, result.target);
    if (mesh != nullptr) {
        update(result);
    }
    return result;
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::prepareCurrent() {
    return prepare(false);
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::prepareLayerSelection() {
    return prepare(true);
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::refreshBound() {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const juce::ScopedLock render(renderGate);
    const GuideCurveProvider::ScopedAccess access(&guides);
    auto result = metadata();
    if (admitted(result)) {
        if (!hasCurrentBinding()) {
            result.status = Status::SourceUnavailable;
        } else {
            update(result);
        }
    }
    return result;
}

FXRasterizer* GuideCurveGraphicSource::bindSelected() {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const juce::ScopedLock render(renderGate);
    bind(library.getCurrentMesh(group), library.currentLayerTarget(group));
    return &selected;
}

void GuideCurveGraphicSource::bindMesh(Mesh* mesh) {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const juce::ScopedLock render(renderGate);
    bind(mesh, library.currentLayerTarget(group));
}

bool GuideCurveGraphicSource::isBoundTo(Mesh* mesh) const {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock render(renderGate);
    return boundMesh == mesh;
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::bindAndUpdate(Mesh* mesh) {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const juce::ScopedLock render(renderGate);
    const GuideCurveProvider::ScopedAccess access(&guides);
    auto result = metadata();
    bind(mesh, result.target);
    if (mesh != nullptr) {
        update(result);
    } else {
        result.status = Status::MissingMesh;
    }
    return result;
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::prepareSelectedTable() {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    const juce::ScopedLock render(renderGate);
    const GuideCurveProvider::ScopedAccess access(&guides);
    auto result = metadata();
    if (!admitted(result)) {
        return result;
    }
    auto* mesh = library.getEffectiveMesh(group);
    if (!hasCurrentBinding()) {
        bind(mesh, result.target);
    }
    update(result);
    guides.fillPreparedTable(result.target.layer, selected.sampler(), mesh->getNumVerts(),
                             selected.canRasterizeWaveform(), GuideCurveRuntime::Preparation::Single);
    ++work.singleTables;
    return result;
}

bool GuideCurveGraphicSource::prepareEditedTable(const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    const juce::ScopedLock audio(audioGate);
    const juce::ScopedLock model(library.getLock());
    if (target.group != group || !library.isLayerTarget(target)
            || expected == nullptr || library.getMesh(group, target.layer) != expected) {
        return false;
    }
    if (library.isCurrentLayerTarget(target) && library.getEffectiveMesh(group) == expected) {
        const auto prepared = prepareSelectedTable();
        return prepared.status == Status::Ready || prepared.status == Status::Empty;
    }
    return guides.prepareTable(target.layer);
}

GuideCurveGraphicSource::Publication GuideCurveGraphicSource::prepareAllTables() {
    const juce::ScopedLock audio(audioGate);
    guides.prepareAllTables();
    return bindAndUpdate(library.getCurrentMesh(group));
}

void GuideCurveGraphicSource::setParameterDetail(bool reduced) {
    selected.update(reduced ? ReduceDetail : RestoreDetail);
}
