#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPlaybackPreparation.h>

#include "TimeGraphicSource.h"
#include "CycleLayerGroups.h"
#include "CycleMorphDocument.h"
#include "GraphicSourceBinding.h"
#include "../Audio/GuideCurveRuntime.h"
#include "../Audio/SynthAudioSource.h"
#include "../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../Curve/Rasterization/Rasterizer/TimeColumnRasterizer.h"
#include "../UI/VisualDsp.h"
#include "../Updating/GraphicRefreshPlan.h"
#include "../Util/CycleEnums.h"

namespace {
    constexpr int group = LayerGroups::GroupTime;
}

TimeGraphicSource::TimeGraphicSource(SingletonRepo& repo) : repo(repo) {
}

GraphicRasterizer& TimeGraphicSource::rasterizer() const {
    return repo.get<TimeRasterizer>("TimeRasterizer");
}

bool TimeGraphicSource::isPreparedBinding(const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return target.group == group && GraphicSourceBinding::isPreparedCurrent(
            library, target, expected, [this] { return rasterizer().boundMesh(); });
}

bool TimeGraphicSource::isCurrentActive() const {
    const auto* props = repo.get<MeshLibrary>("MeshLibrary").getCurrentProps(group);
    return props != nullptr && props->active;
}

bool TimeGraphicSource::envelopeAffectsCrossSection(int envelopeGroup) const {
    if (envelopeGroup != LayerGroups::GroupScratch
            || repo.get<CycleMorphDocument>("CycleMorphDocument").getPrimaryDimension() != Vertex::Time) {
        return false;
    }
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto* props = library.getCurrentProps(group);
    const auto types = library.getMeshTypesAffectedByCurrent(envelopeGroup);
    const GraphicRefreshPlan plan(types, repo.get<Settings>("Settings").getGlobalSetting(AppSettings::ViewStage));
    return props != nullptr && props->scratchChan >= 0 && types.contains(group)
            && plan.contains(GraphicRefreshPlan::Target::Time);
}

bool TimeGraphicSource::guideAffectsCrossSection() const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto types = library.getMeshTypesAffectedByCurrent(LayerGroups::GroupGuideCurve);
    const GraphicRefreshPlan plan(types, repo.get<Settings>("Settings").getGlobalSetting(AppSettings::ViewStage));
    return (types.contains(group) && plan.contains(GraphicRefreshPlan::Target::Time))
            || (plan.contains(GraphicRefreshPlan::Target::Scratch)
                    && envelopeAffectsCrossSection(LayerGroups::GroupScratch));
}

GraphicRasterizer* TimeGraphicSource::configure() {
    auto& selected = rasterizer();
    selected.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
    return &selected;
}

GraphicRasterizer* TimeGraphicSource::bindCurrent() {
    return bindMesh(repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(group));
}

GraphicRasterizer* TimeGraphicSource::bindMesh(Mesh* mesh) {
    auto* selected = configure();
    selected->setMesh(mesh);
    return selected;
}

GraphicRasterizer* TimeGraphicSource::updateEffectiveBinding() {
    auto* selected = bindCurrent();
    selected->performUpdate(Update);
    return selected;
}

GraphicRasterizer* TimeGraphicSource::bindSelectedAndSeed() {
    auto* selected = configure();
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    selected->setMesh(library.getCurrentMesh(group));
    selected->setNoiseSeed(Cycle::Rasterization::TimeColumnRasterizer::noiseSeedForLayer(library.getCurrentIndex(group)));
    return selected;
}

void TimeGraphicSource::setParameterDetail(bool reduced) {
    rasterizer().update(reduced ? ReduceDetail : RestoreDetail);
}

bool TimeGraphicSource::parameterDetailReduced() const {
    return rasterizer().isDetailReduced();
}

TimeGraphicSource::Publication TimeGraphicSource::metadata(Mesh* mesh) const {
    Publication result;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    result.layer = library.getCurrentIndex(group);
    result.primaryAxis = repo.get<CycleMorphDocument>("CycleMorphDocument").getPrimaryDimension();
    result.active = isCurrentActive();
    result.drawScales = repo.get<Settings>("Settings").getGlobalSetting(AppSettings::DrawScales) != 0;
    result.status = mesh == nullptr ? Status::MissingMesh : Status::Empty;
    return result;
}

TimeGraphicSource::Status TimeGraphicSource::admit(Mesh* mesh, int layerIndex) {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto& layers = library.getLayerGroup(group);
    if (layers.availability != MeshLibrary::Availability::Available
            || !juce::isPositiveAndBelow(layerIndex, layers.size())
            || layers.layers[static_cast<std::size_t>(layerIndex)].availability != MeshLibrary::Availability::Available) {
        return Status::SourceUnavailable;
    }
    if (mesh == nullptr) {
        return Status::MissingMesh;
    }
    ++work.guideChecks;
    if (!GuideCurveRuntime::referencesAvailable(*mesh,
            dynamic_cast<GuideCurveRuntime*>(repo.getGuideCurveProviderPtr()))) {
        return Status::GuidesUnavailable;
    }
    return mesh->hasEnoughCubesForCrossSection() ? Status::Ready : Status::Empty;
}

TimeGraphicSource::Publication TimeGraphicSource::inspectCurrent() {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto* mesh = library.getCurrentMesh(group);
    auto result = metadata(mesh);
    result.status = admit(mesh, result.layer);
    return result;
}

TimeGraphicSource::Publication TimeGraphicSource::prepareCrossSection() {
    return prepare(Intent::CrossSection);
}

TimeGraphicSource::Publication TimeGraphicSource::prepareEffectiveBinding() {
    return prepare(Intent::EffectiveBinding);
}

TimeGraphicSource::Publication TimeGraphicSource::prepareLayerSelectionAndEffectiveBinding() {
    return prepare(Intent::LayerSelectionEffectiveBinding);
}

TimeGraphicSource::Publication TimeGraphicSource::preparePrimaryPosition(float acceptedProgress) {
    return prepare(Intent::PrimaryPosition, acceptedProgress);
}

TimeGraphicSource::Publication TimeGraphicSource::preparePrimaryPositionWithEstablishedSeeds(float acceptedProgress) {
    return prepare(Intent::EstablishedPrimaryPosition, acceptedProgress);
}

TimeGraphicSource::Publication TimeGraphicSource::prepareLayerSelection() {
    return prepare(Intent::LayerSelection);
}

TimeGraphicSource::Publication TimeGraphicSource::prepareLayerSelectionAndRefresh() {
    return prepare(Intent::LayerSelectionRefresh);
}

TimeGraphicSource::Publication TimeGraphicSource::prepareEstablishedState(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    Publication result;
    result.layer = target.layer;
    result.status = Status::SourceUnavailable;
    if (!isPreparedBinding(target, expected)) {
        return result;
    }
    auto* mesh = repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(group);
    result = metadata(mesh);
    result.status = admit(mesh, result.layer);
    if (result.status == Status::Ready || result.status == Status::Empty) {
        updateEstablished(result);
    }
    return result;
}

TimeGraphicSource::Publication TimeGraphicSource::prepareBoundEdit(const Mesh* expected) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    auto* mesh = repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(group);
    auto result = metadata(mesh);
    auto& selected = rasterizer();
    if (expected == nullptr || mesh != expected || selected.createRenderState().mesh != expected) {
        result.status = Status::SourceUnavailable;
        return result;
    }
    updateEstablished(result);
    return result;
}

void TimeGraphicSource::updateEstablished(Publication& publication) {
    rasterizer().performUpdate(Update);
    ++work.crossSections;
    capture(publication);
}

TimeGraphicSource::Publication TimeGraphicSource::prepare(Intent intent, std::optional<float> primaryProgress) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto* mesh = intent == Intent::LayerSelection ? library.getCurrentMesh(group) : library.getEffectiveMesh(group);
    auto result = metadata(mesh);
    if (primaryProgress.has_value()
            && *primaryProgress != repo.get<CycleMorphDocument>("CycleMorphDocument").getValue(result.primaryAxis)) {
        result.status = Status::SourceUnavailable;
        return result;
    }
    result.status = admit(mesh, result.layer);
    if (result.status != Status::Ready && result.status != Status::Empty) {
        return result;
    }

    if (intent == Intent::LayerSelectionEffectiveBinding) {
        bindSelectedAndSeed();
    }
    if (intent == Intent::EffectiveBinding || intent == Intent::LayerSelectionEffectiveBinding) {
        updateEffectiveBinding();
    } else {
        if (intent == Intent::LayerSelectionRefresh) {
            bindSelectedAndSeed();
        }
        auto* selected = intent == Intent::LayerSelection ? bindSelectedAndSeed() : bindCurrent();
        updateSelected(intent, *selected);
    }
    ++work.crossSections;
    capture(result);
    return result;
}

void TimeGraphicSource::updateSelected(Intent intent, GraphicRasterizer& selected) {
    if (intent == Intent::LayerSelection) {
        selected.update(Update);
    } else if (intent == Intent::PrimaryPosition) {
        using Playback = Cycle::Rasterization::GraphicPlaybackPreparation;
        Playback::update(selected, Playback::Domain::Time);
        Playback::pullAndSeed(repo.get<SpectRasterizer>("SpectRasterizer"), Playback::Domain::Magnitude);
        Playback::pullAndSeed(repo.get<PhaseRasterizer>("PhaseRasterizer"), Playback::Domain::Phase);
    } else {
        selected.pullModPositionAndAdjust();
        if (intent == Intent::CrossSection || intent == Intent::LayerSelectionRefresh) {
            selected.getMorphPosition().updateToTarget();
        }
        selected.performUpdate(Update);
    }
}

void TimeGraphicSource::capture(Publication& publication) const {
    publication.snapshot = rasterizer().snapshotView();
    publication.status = publication.snapshot.isSampleable() ? Status::Ready : Status::Empty;
}

TimeGraphicSource::Publication TimeGraphicSource::preparedCurrent() const {
    auto result = metadata(repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(group));
    if (result.status != Status::MissingMesh) {
        capture(result);
    }
    return result;
}
