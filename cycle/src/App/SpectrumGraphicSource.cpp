#include <App/AppConstants.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPlaybackPreparation.h>

#include "SpectrumGraphicSource.h"
#include "GraphicSourceBinding.h"
#include "CycleLayerGroups.h"
#include "CycleMorphDocument.h"
#include "../Audio/GuideCurveRuntime.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Audio/SynthAudioSource.h"
#include "../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../UI/VisualDsp.h"
#include "../Updating/GraphicRefreshPlan.h"
#include "../Util/CycleEnums.h"

SpectrumGraphicSource::SpectrumGraphicSource(SingletonRepo& repo) : repo(repo) {
}

int SpectrumGraphicSource::currentGroup() const {
    return repo.get<Settings>("Settings").getGlobalSetting(AppSettings::MagnitudeDrawMode) == 1
            ? LayerGroups::GroupSpect : LayerGroups::GroupPhase;
}

GraphicRasterizer& SpectrumGraphicSource::rasterizerFor(int group) const {
    return repo.get<GraphicRasterizer>(group == LayerGroups::GroupSpect ? "SpectRasterizer" : "PhaseRasterizer");
}

bool SpectrumGraphicSource::isCurrentActive() const {
    const auto* props = repo.get<MeshLibrary>("MeshLibrary").getCurrentProps(currentGroup());
    return props != nullptr && props->active;
}

bool SpectrumGraphicSource::curveIsBipolar(bool magnitude, int spectralMode) {
    return !magnitude || spectralMode == static_cast<int>(OscillatorLayerState::Mode::Subtractive);
}

int SpectrumGraphicSource::displayedColumnIndex(float progress, std::size_t count) {
    if (count == 0) {
        return -1;
    }
    return static_cast<int>(progress * (count - 1));
}

bool SpectrumGraphicSource::envelopeAffectsCrossSection(int group) const {
    if (group != LayerGroups::GroupScratch) {
        return false;
    }
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto* props = library.getCurrentProps(currentGroup());
    const auto types = library.getMeshTypesAffectedByCurrent(group);
    const GraphicRefreshPlan plan(types, repo.get<Settings>("Settings").getGlobalSetting(AppSettings::ViewStage));
    return props != nullptr && props->scratchChan >= 0 && types.contains(currentGroup())
            && plan.contains(GraphicRefreshPlan::Target::Spectrum);
}

bool SpectrumGraphicSource::guideAffectsCrossSection() const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto types = library.getMeshTypesAffectedByCurrent(LayerGroups::GroupGuideCurve);
    const GraphicRefreshPlan plan(types, repo.get<Settings>("Settings").getGlobalSetting(AppSettings::ViewStage));
    return (types.contains(currentGroup()) && plan.contains(GraphicRefreshPlan::Target::Spectrum))
            || (plan.contains(GraphicRefreshPlan::Target::Scratch)
                    && envelopeAffectsCrossSection(LayerGroups::GroupScratch));
}

GraphicRasterizer* SpectrumGraphicSource::configure() {
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    auto& magnitude = rasterizerFor(LayerGroups::GroupSpect);
    magnitude.setDims(dimensions);
    rasterizerFor(LayerGroups::GroupPhase).setDims(dimensions);
    return &magnitude;
}

GraphicRasterizer* SpectrumGraphicSource::bindCurrent() {
    return bindEffective(currentGroup());
}

GraphicRasterizer* SpectrumGraphicSource::bindEffective(int group) {
    return bindMesh(group, repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(group));
}

GraphicRasterizer* SpectrumGraphicSource::updateEffectiveBinding(int group) {
    auto* selected = bindEffective(group);
    selected->performUpdate(Update);
    return selected;
}

GraphicRasterizer* SpectrumGraphicSource::bindMesh(int group, Mesh* mesh) {
    auto& rasterizer = rasterizerFor(group);
    rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
    rasterizer.setMesh(mesh);
    return &rasterizer;
}

GraphicRasterizer* SpectrumGraphicSource::updateLayerSelection() {
    const int group = currentGroup();
    auto* selected = bindMesh(group, repo.get<MeshLibrary>("MeshLibrary").getCurrentMesh(group));
    selected->performUpdate(Update);
    return selected;
}

void SpectrumGraphicSource::setParameterDetail(int group, bool reduced) {
    if (group != LayerGroups::GroupSpect && group != LayerGroups::GroupPhase) {
        return;
    }
    const bool magnitude = group == LayerGroups::GroupSpect;
    const bool postSpectrum = repo.get<Settings>("Settings").getGlobalSetting(AppSettings::ViewStage)
            >= ViewStages::PostSpectrum;
    const auto update = reduced ? ReduceDetail : RestoreDetail;
    if (magnitude || postSpectrum) {
        rasterizerFor(LayerGroups::GroupSpect).performUpdate(update);
    }
    if (!magnitude || postSpectrum) {
        rasterizerFor(LayerGroups::GroupPhase).performUpdate(update);
    }
}

SpectrumGraphicSource::DisplayModeResult SpectrumGraphicSource::selectDisplayMode(bool magnitude, bool force) {
    auto& setting = repo.get<Settings>("Settings").getGlobalSetting(AppSettings::MagnitudeDrawMode);
    if (!force && (setting == 1) == magnitude) {
        return { false, &rasterizerFor(currentGroup()) };
    }
    setting = magnitude ? 1 : 0;
    return { true, bindCurrent() };
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::metadata(Mesh* mesh, int group) const {
    Publication publication;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& settings = repo.get<Settings>("Settings");
    auto& constants = repo.get<AppConstants>("AppConstants");
    auto& morph = repo.get<CycleMorphDocument>("CycleMorphDocument");
    publication.group = group;
    publication.target = library.currentLayerTarget(publication.group);
    publication.layer = library.getCurrentIndex(publication.group);
    publication.magnitude = publication.group == LayerGroups::GroupSpect;
    publication.primaryAxis = morph.getPrimaryDimension();
    publication.midiKey = morph.getCurrentMidiKey();
    publication.phaseScale = repo.get<VisualDsp>("VisualDsp").getPhaseScaleFactor();
    publication.amplitudeTension = constants.getAppConstant(Constants::AmpTensionScale);
    publication.frequencyMinimum = -constants.getRealAppConstant(Constants::FreqMargin);
    publication.frequencyMaximum = 1.f - publication.frequencyMinimum;
    publication.drawScales = settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    if (const auto* props = library.getCurrentProps(publication.group)) {
        publication.active = props->active;
        publication.mode = props->mode;
        publication.range = props->range;
    }
    publication.bipolar = curveIsBipolar(publication.magnitude, publication.mode);
    publication.status = mesh == nullptr ? Status::MissingMesh : Status::Empty;
    return publication;
}

void SpectrumGraphicSource::capture(Publication& publication) const {
    publication.snapshot = rasterizerFor(publication.group).snapshotView();
    publication.status = publication.snapshot.isSampleable() ? Status::Ready : Status::Empty;
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::prepareCrossSection() {
    return prepare(Intent::CrossSection);
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::prepareEffectiveBinding() {
    return prepare(Intent::EffectiveBinding);
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::preparePrimaryPosition(float acceptedProgress) {
    return prepare(Intent::PrimaryPosition, acceptedProgress);
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::preparePrimaryPositionWithEstablishedSeeds(float acceptedProgress) {
    return prepare(Intent::EstablishedPrimaryPosition, acceptedProgress);
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::prepareLayerSelection() {
    return prepare(Intent::LayerSelection);
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::prepareEstablishedState(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    Publication publication;
    publication.target = target;
    publication.group = target.group;
    publication.status = Status::SourceUnavailable;
    if (!isPreparedBinding(target, expected)) {
        return publication;
    }
    if (repo.get<Settings>("Settings").getGlobalSetting(AppSettings::DrawWave)) {
        publication.status = Status::UnsupportedDrawWave;
        return publication;
    }
    auto* mesh = repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(target.group);
    publication = metadata(mesh, target.group);
    publication.status = admit(publication, *mesh);
    if (publication.status == Status::Ready) {
        updateEstablished(publication);
    }
    return publication;
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::prepareBoundEdit(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    if (!isBoundTo(target, expected)) {
        Publication publication;
        publication.target = target;
        publication.group = target.group;
        publication.status = Status::SourceUnavailable;
        return publication;
    }
    auto publication = metadata(library.getEffectiveMesh(target.group), target.group);
    updateEstablished(publication);
    return publication;
}

void SpectrumGraphicSource::updateEstablished(Publication& publication) {
    rasterizerFor(publication.group).performUpdate(Update);
    ++work.crossSections;
    capture(publication);
}

void SpectrumGraphicSource::completeSelectionRelease(const Mesh& mesh) {
    ++work.selectionReleases;
    if (mesh.getNumCubes() < 6) {
        repo.get<SynthAudioSource>("SynthAudioSource").enablementChanged();
        ++work.audioEnablementRefreshes;
    }
}

SpectrumGraphicSource::Status SpectrumGraphicSource::admit(const Publication& publication, Mesh& mesh) {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    if (library.getLayerGroup(publication.group).availability != MeshLibrary::Availability::Available
            || library.getCurrentLayer(publication.group).availability != MeshLibrary::Availability::Available) {
        return Status::SourceUnavailable;
    }
    ++work.guideChecks;
    if (!GuideCurveRuntime::referencesAvailable(mesh,
            dynamic_cast<GuideCurveRuntime*>(repo.getGuideCurveProviderPtr()))) {
        return Status::GuidesUnavailable;
    }
    return Status::Ready;
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::prepare(Intent intent, std::optional<float> primaryProgress) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculationLock(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto* mesh = intent == Intent::LayerSelection
            ? library.getCurrentMesh(currentGroup()) : library.getEffectiveMesh(currentGroup());
    auto publication = metadata(mesh, currentGroup());
    if (repo.get<Settings>("Settings").getGlobalSetting(AppSettings::DrawWave)) {
        publication.status = Status::UnsupportedDrawWave;
        return publication;
    }
    if (publication.status == Status::MissingMesh) {
        return publication;
    }
    if (primaryProgress.has_value()
            && *primaryProgress != repo.get<CycleMorphDocument>("CycleMorphDocument").getValue(publication.primaryAxis)) {
        publication.status = Status::SourceUnavailable;
        return publication;
    }
    publication.status = admit(publication, *mesh);
    if (publication.status != Status::Ready) {
        return publication;
    }
    if (intent == Intent::LayerSelection) {
        updateLayerSelection();
    } else if (intent == Intent::EffectiveBinding) {
        updateEffectiveBinding(publication.group);
    } else {
        updateSelected(intent, *bindCurrent(), publication.group);
    }
    ++work.crossSections;
    capture(publication);
    return publication;
}

void SpectrumGraphicSource::updateSelected(Intent intent, GraphicRasterizer& rasterizer, int group) {
    if (intent == Intent::PrimaryPosition) {
        preparePrimaryCrossSection(group);
    } else {
        rasterizer.pullModPositionAndAdjust();
        if (intent == Intent::CrossSection) {
            rasterizer.getMorphPosition().updateToTarget();
        }
        rasterizer.performUpdate(Update);
    }
}

void SpectrumGraphicSource::preparePrimaryCrossSection(int group) {
    using Preparation = Cycle::Rasterization::GraphicPlaybackPreparation;
    Preparation::pullAndSeed(repo.get<TimeRasterizer>("TimeRasterizer"), Preparation::Domain::Time);
    auto& magnitude = rasterizerFor(LayerGroups::GroupSpect);
    auto& phase = rasterizerFor(LayerGroups::GroupPhase);
    if (group == LayerGroups::GroupSpect) {
        Preparation::update(magnitude, Preparation::Domain::Magnitude);
        Preparation::pullAndSeed(phase, Preparation::Domain::Phase);
    } else {
        Preparation::pullAndSeed(magnitude, Preparation::Domain::Magnitude);
        Preparation::update(phase, Preparation::Domain::Phase);
    }
}

SpectrumGraphicSource::Publication SpectrumGraphicSource::preparedCurrent() const {
    auto publication = metadata(repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(currentGroup()), currentGroup());
    if (publication.status != Status::MissingMesh) {
        capture(publication);
    }
    return publication;
}

bool SpectrumGraphicSource::isPreparedBinding(const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return expected != nullptr && target.group == currentGroup() && GraphicSourceBinding::isPreparedCurrent(
            library, target, expected, [this, &target] { return rasterizerFor(target.group).boundMesh(); });
}

bool SpectrumGraphicSource::isBoundTo(const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return expected != nullptr && (target.group == LayerGroups::GroupSpect || target.group == LayerGroups::GroupPhase)
            && library.isCurrentLayerTarget(target) && library.getCurrentMesh(target.group) == expected
            && library.getEffectiveMesh(target.group) == expected && rasterizerFor(target.group).boundMesh() == expected
            && library.getLayerGroup(target.group).availability == MeshLibrary::Availability::Available
            && library.getCurrentLayer(target.group).availability == MeshLibrary::Availability::Available
            && repo.get<Settings>("Settings").getGlobalSetting(AppSettings::DrawWave) == 0;
}
