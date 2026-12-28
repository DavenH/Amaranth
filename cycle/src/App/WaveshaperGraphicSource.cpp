#include <App/SingletonRepo.h>
#include <App/Settings.h>
#include <Audio/Effects/WaveShaper.h>
#include <Audio/SynthAudioSource.h>
#include <Inter/MeshInteractionRefresh.h>

#include "WaveshaperGraphicSource.h"
#include "CycleLayerGroups.h"
#include "GraphicSourceBinding.h"
#include "../Util/CycleEnums.h"

WaveshaperGraphicSource::WaveshaperGraphicSource(SingletonRepo& repo) : repo(repo) {
}

void WaveshaperGraphicSource::bindMesh(Mesh* mesh) {
    repo.get<Waveshaper>("Waveshaper").bindMesh(mesh);
}

void WaveshaperGraphicSource::bindAndUpdate(Mesh* mesh) {
    repo.get<Waveshaper>("Waveshaper").setMeshAndUpdate(mesh);
}

Rasterization::SnapshotView WaveshaperGraphicSource::preparedCurrent() const {
    return repo.get<Waveshaper>("Waveshaper").renderProduct();
}

bool WaveshaperGraphicSource::isCurrentActive() const {
    return repo.get<Waveshaper>("Waveshaper").isEnabled();
}

bool WaveshaperGraphicSource::isBoundTo(const Mesh* expected) const {
    return repo.get<Waveshaper>("Waveshaper").usesMesh(expected);
}

bool WaveshaperGraphicSource::isPreparedBinding(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return target.group == LayerGroups::GroupWaveshaper
            && GraphicSourceBinding::isCurrentDurable(library, target, expected) && isBoundTo(expected);
}

bool WaveshaperGraphicSource::isPreparedDisplay(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return target.group == LayerGroups::GroupWaveshaper
            && GraphicSourceBinding::isPreparedCurrent(library, target, expected, [this, expected] {
                return isBoundTo(expected) ? expected : nullptr;
            });
}

bool WaveshaperGraphicSource::prepareBoundEdit(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    const juce::ScopedLock audio(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    if (!isPreparedBinding(target, expected)) {
        return false;
    }
    repo.get<Waveshaper>("Waveshaper").updateDspSync();
    return true;
}

WaveshaperGraphicSource::Refresh WaveshaperGraphicSource::postUpdate(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    Refresh result;
    MeshInteractionRefresh::Hooks hooks;
    hooks.prepareRaw = [&] {
        result.prepared = prepareBoundEdit(target, expected);
        return result.prepared;
    };
    hooks.isCurrentActive = [this] { return isCurrentActive(); };
    hooks.realtime = [this] {
        return repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
    };
    hooks.queueUpdate = [&result] {
        result.globalRefresh = true;
        return true;
    };
    MeshInteractionRefresh::postUpdate(hooks);
    return result;
}

void WaveshaperGraphicSource::setParameterDetail(bool reduced) {
    repo.get<Waveshaper>("Waveshaper").rasterizerUpdates().update(reduced ? ReduceDetail : RestoreDetail);
}
