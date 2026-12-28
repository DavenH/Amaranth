#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Multisample.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>

#include "EnvelopeGraphicSource.h"
#include "CycleLayerGroups.h"
#include "EnvRasterizerServices.h"
#include "../Audio/GuideCurveRuntime.h"
#include "../Util/CycleEnums.h"

EnvelopeGraphicSource::EnvelopeGraphicSource(SingletonRepo& repo) : repo(repo) {
}

int EnvelopeGraphicSource::currentGroup() const {
    return repo.get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentEnvGroup);
}

EnvRasterizer* EnvelopeGraphicSource::envelopeRasterizer(int group) const {
    switch (group) {
        case LayerGroups::GroupVolume:  return &repo.get<EnvVolumeRast>("EnvVolumeRast").get();
        case LayerGroups::GroupPitch:   return &repo.get<EnvPitchRast>("EnvPitchRast").get();
        case LayerGroups::GroupScratch: return &repo.get<EnvScratchRast>("EnvScratchRast").get();
        default:                       return nullptr;
    }
}

Rasterization::Rasterizer* EnvelopeGraphicSource::rasterizerFor(int group) const {
    if (auto* envelope = envelopeRasterizer(group)) {
        return envelope;
    }
    return group == LayerGroups::GroupWavePitch ? &repo.get<FXRasterizer>("EnvWavePitchRast") : nullptr;
}

Mesh* EnvelopeGraphicSource::meshFor(int group) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return group == LayerGroups::GroupWavePitch
            ? library.getEffectiveMesh(group) : library.getCurrentEnvMesh(group);
}

Rasterization::Rasterizer* EnvelopeGraphicSource::bind(int group, Binding binding) {
    auto applyBinding = [&](auto& rasterizer) -> Rasterization::Rasterizer* {
        if (binding != Binding::CurrentLayerMesh) {
            rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
        }
        if (binding != Binding::ConfigureOnly) {
            auto* mesh = binding == Binding::CurrentLayerMesh
                    ? repo.get<MeshLibrary>("MeshLibrary").getCurrentEnvMesh(group) : meshFor(group);
            const bool retainWavePitchBinding = binding == Binding::GraphicalMesh
                    && group == LayerGroups::GroupWavePitch && mesh == nullptr;
            if (!retainWavePitchBinding) {
                rasterizer.setMesh(mesh);
            }
        }
        return &rasterizer;
    };

    if (auto* envelope = envelopeRasterizer(group)) {
        return applyBinding(*envelope);
    }
    if (group == LayerGroups::GroupWavePitch) {
        return applyBinding(repo.get<FXRasterizer>("EnvWavePitchRast"));
    }
    return nullptr;
}

Rasterization::Rasterizer* EnvelopeGraphicSource::configureCurrent() {
    return bind(currentGroup(), Binding::ConfigureOnly);
}

Rasterization::Rasterizer* EnvelopeGraphicSource::bindCurrent() {
    return bind(currentGroup(), Binding::GraphicalMesh);
}

void EnvelopeGraphicSource::rebindCurrentLayerMesh() {
    bind(currentGroup(), Binding::CurrentLayerMesh);
}

void EnvelopeGraphicSource::rebindCurrentMeshes() {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
        envelopeRasterizer(group)->setMesh(library.getCurrentEnvMesh(group));
    }
}

void EnvelopeGraphicSource::bindMesh(int group, EnvelopeMesh* mesh) {
    if (auto* envelope = envelopeRasterizer(group)) {
        envelope->setMesh(mesh);
    }
}

bool EnvelopeGraphicSource::isCurrentEffective(const MeshLibrary::LayerTarget& target,
                                              const Mesh* expectedMesh) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return expectedMesh != nullptr && target.group == currentGroup()
            && library.isCurrentLayerTarget(target) && library.getEffectiveMesh(target.group) == expectedMesh;
}

EnvelopeGraphicSource::Publication EnvelopeGraphicSource::bindAndUpdate(const MeshLibrary::LayerTarget& target,
                                                                       EnvelopeMesh* mesh, Duration duration) {
    auto* envelope = envelopeRasterizer(target.group);
    if (envelope == nullptr || !isCurrentEffective(target, mesh)) {
        return {};
    }
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    envelope->setMesh(mesh);
    envelope->performUpdate(Update);
    return preparedBinding(target, mesh, duration).value_or(Publication {});
}

std::optional<EnvelopeGraphicSource::Publication> EnvelopeGraphicSource::preparedBinding(
        const MeshLibrary::LayerTarget& target, const Mesh* expectedMesh, Duration duration) const {
    if (!isCurrentEffective(target, expectedMesh) || !isRoleBoundTo(target.group, expectedMesh)) {
        return std::nullopt;
    }
    auto publication = metadata(target.group, duration);
    capturePrepared(publication);
    return publication;
}

bool EnvelopeGraphicSource::isActive(int group) const {
    if (group == LayerGroups::GroupWavePitch) {
        return repo.get<Multisample>("Multisample").getCurrentSample() != nullptr;
    }
    const auto* props = repo.get<MeshLibrary>("MeshLibrary").getCurrentEnvProps(group);
    return props != nullptr && props->active;
}

Mesh* EnvelopeGraphicSource::authoredMesh(Mesh* wavePitchFallback) const {
    if (auto* envelope = envelopeRasterizer(currentGroup())) {
        return envelope->getCurrentMesh();
    }
    if (auto* mesh = repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(LayerGroups::GroupWavePitch)) {
        return mesh;
    }
    return wavePitchFallback;
}

bool EnvelopeGraphicSource::isCurrentActive() const {
    return rasterizerFor(currentGroup()) != nullptr && isActive(currentGroup());
}

bool EnvelopeGraphicSource::guidesAvailable(const Mesh& mesh) const {
    return GuideCurveRuntime::referencesAvailable(mesh,
            dynamic_cast<GuideCurveRuntime*>(repo.getGuideCurveProviderPtr()));
}

EnvelopeGraphicSource::Publication EnvelopeGraphicSource::metadata(int group, Duration duration) const {
    Publication publication;
    publication.group = group;
    publication.duration = duration;
    if (rasterizerFor(group) == nullptr) {
        return publication;
    }

    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    publication.layer = library.getCurrentIndex(group);
    publication.target = library.currentLayerTarget(group);
    publication.status = meshFor(group) == nullptr ? Status::MissingMesh : Status::Empty;
    publication.envelope = envelopeRasterizer(group) != nullptr;
    publication.active = isActive(group);
    publication.bipolar = group == LayerGroups::GroupPitch || group == LayerGroups::GroupWavePitch;
    publication.drawScales = repo.get<Settings>("Settings").getGlobalSetting(AppSettings::DrawScales) != 0;

    if (const auto* props = library.getCurrentEnvProps(group)) {
        publication.logarithmic = props->logarithmic;
        publication.tempoSync = props->tempoSync;
        publication.dynamic = props->dynamic;
        publication.global = props->global;
        publication.scale = props->scale;
        publication.effectiveScale = props->getEffectiveScale();
    }
    return publication;
}

void EnvelopeGraphicSource::capturePrepared(Publication& publication) const {
    auto* rasterizer = rasterizerFor(publication.group);
    publication.snapshot = rasterizer->snapshotView();
    const auto& intercepts = publication.snapshot.intercepts();
    if (!intercepts.empty()) {
        publication.end = intercepts.back().x;
    }
    if (auto* envelope = envelopeRasterizer(publication.group)) {
        int loopIndex, sustainIndex;
        envelope->getIndices(loopIndex, sustainIndex);
        if (juce::isPositiveAndBelow(loopIndex, static_cast<int>(intercepts.size()))) {
            publication.loopStart = intercepts[loopIndex].x;
        }
        if (juce::isPositiveAndBelow(sustainIndex, static_cast<int>(intercepts.size()))) {
            publication.sustain = intercepts[sustainIndex].x;
        }
    }
    publication.status = publication.snapshot.isSampleable() ? Status::Ready : Status::Empty;
}

bool EnvelopeGraphicSource::available(Publication& publication) const {
    if (publication.status == Status::InvalidGroup || publication.status == Status::MissingMesh) {
        return false;
    }
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const int group = publication.group;
    if (library.getLayerGroup(group).availability != MeshLibrary::Availability::Available
            || library.getCurrentLayer(group).availability != MeshLibrary::Availability::Available
            || (publication.envelope && !guidesAvailable(*meshFor(group)))) {
        publication.status = Status::GuidesUnavailable;
        return false;
    }
    return true;
}

void EnvelopeGraphicSource::configureEnvelope(EnvRasterizer& envelope, MorphPosition& position) {
    position.updateToTarget();
    position.resetTime();
    envelope.setMorphPosition(position);
    // EnvelopeInter2D::delegateUpdate owns this graphical sampling choice, not playback mode.
    envelope.setWantOneSamplePerCycle(false);
}

EnvelopeGraphicSource::Publication EnvelopeGraphicSource::prepareCrossSection(MorphPosition position, Duration duration) {
    const int group = currentGroup();
    auto publication = metadata(group, duration);
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    if (!available(publication)) {
        return publication;
    }

    auto* rasterizer = bind(group, Binding::GraphicalMesh);
    if (auto* envelope = envelopeRasterizer(group)) {
        configureEnvelope(*envelope, position);
    }
    rasterizer->update(Update);
    capturePrepared(publication);
    return publication;
}

EnvelopeGraphicSource::Publication EnvelopeGraphicSource::prepareBoundEdit(const Mesh* expectedMesh, Duration duration) {
    const juce::ScopedLock sourceLock(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    const int group = currentGroup();
    auto publication = metadata(group, duration);
    auto* selected = rasterizerFor(group);
    if (selected == nullptr) {
        return publication;
    }
    if (!isBoundTo(expectedMesh)) {
        publication.status = Status::MissingMesh;
        return publication;
    }
    selected->performUpdate(Update);
    capturePrepared(publication);
    return publication;
}

bool EnvelopeGraphicSource::isBoundTo(const Mesh* expectedMesh) const {
    const int group = currentGroup();
    return isRoleBoundTo(group, expectedMesh) && meshFor(group) == expectedMesh;
}

bool EnvelopeGraphicSource::isRoleBoundTo(int group, const Mesh* expectedMesh) const {
    if (expectedMesh == nullptr || rasterizerFor(group) == nullptr) {
        return false;
    }
    if (const auto* envelope = envelopeRasterizer(group)) {
        return envelope->getEnvMesh() == expectedMesh;
    }
    return repo.get<FXRasterizer>("EnvWavePitchRast").getMesh() == expectedMesh;
}

void EnvelopeGraphicSource::setParameterDetail(bool reduced) {
    if (auto* selected = rasterizerFor(currentGroup())) {
        selected->update(reduced ? ReduceDetail : RestoreDetail);
    }
}

Rasterization::SamplerView EnvelopeGraphicSource::samplerCurrent() const {
    const auto* selected = rasterizerFor(currentGroup());
    return selected != nullptr ? selected->sampler() : Rasterization::SamplerView {};
}

EnvelopeGraphicSource::Publication EnvelopeGraphicSource::snapshotCurrent(Duration duration) const {
    auto publication = metadata(currentGroup(), duration);
    const GuideCurveProvider::ScopedAccess access(repo.getGuideCurveProviderPtr());
    if (available(publication)) {
        capturePrepared(publication);
    }
    return publication;
}

bool EnvelopeGraphicSource::updateMetadata(Publication& publication, Duration duration) const {
    auto display = metadata(currentGroup(), duration);
    if (display.group != publication.group || display.layer != publication.layer
            || !repo.get<MeshLibrary>("MeshLibrary").isCurrentLayerTarget(publication.target)) {
        return false;
    }
    display.target = publication.target;
    display.snapshot = publication.snapshot;
    display.status = publication.status;
    display.loopStart = publication.loopStart;
    display.sustain = publication.sustain;
    display.end = publication.end;
    publication = std::move(display);
    return true;
}

EnvelopeGraphicSource::Publication EnvelopeGraphicSource::preparedCurrent(Duration duration) const {
    auto publication = metadata(currentGroup(), duration);
    if (publication.status != Status::InvalidGroup && publication.status != Status::MissingMesh) {
        capturePrepared(publication);
    }
    return publication;
}
