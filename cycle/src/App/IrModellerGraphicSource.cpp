#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/IrModeller.h>
#include <Audio/SynthAudioSource.h>
#include <Inter/MeshInteractionRefresh.h>

#include "IrModellerGraphicSource.h"
#include "CycleLayerGroups.h"
#include "GraphicSourceBinding.h"
#include "../Util/CycleEnums.h"

IrModellerGraphicSource::IrModellerGraphicSource(SingletonRepo& repo) : repo(repo) {
}

void IrModellerGraphicSource::bindMesh(Mesh* mesh) {
    repo.get<IrModeller>("IrModeller").bindMesh(mesh);
}

void IrModellerGraphicSource::bindAndUpdate(Mesh* mesh) {
    repo.get<IrModeller>("IrModeller").setMeshAndUpdate(mesh);
}

Rasterization::SnapshotView IrModellerGraphicSource::preparedCurrent() const {
    return repo.get<IrModeller>("IrModeller").renderProduct();
}

bool IrModellerGraphicSource::isBoundToBoth(const Mesh* expected) const {
    return repo.get<IrModeller>("IrModeller").usesMesh(expected);
}

bool IrModellerGraphicSource::isCurrentDisplayBinding(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return target.group == LayerGroups::GroupIrModeller
            && GraphicSourceBinding::isPreparedCurrent(library, target, expected, [this, expected] {
                return isBoundToBoth(expected) ? expected : nullptr;
            });
}

bool IrModellerGraphicSource::isCurrentBinding(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return target.group == LayerGroups::GroupIrModeller
            && GraphicSourceBinding::isCurrentDurable(library, target, expected) && isBoundToBoth(expected);
}

bool IrModellerGraphicSource::prepareBoundEdit(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    const juce::ScopedLock audio(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    if (!isCurrentBinding(target, expected)) {
        return false;
    }
    repo.get<IrModeller>("IrModeller").updateDspSync();
    return isCurrentBinding(target, expected);
}

bool IrModellerGraphicSource::prepareAuthoredEdit(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    const juce::ScopedLock audio(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    auto& effect = repo.get<IrModeller>("IrModeller");
    const IrModeller::ResourceAccess access(effect);
    if (!isCurrentBinding(target, expected)) {
        return false;
    }
    return effect.isUsingWave() || prepareBoundEdit(target, expected);
}

bool IrModellerGraphicSource::prepareRaw(const MeshLibrary::LayerTarget& target) {
    return prepareRaw(target, Update);
}

bool IrModellerGraphicSource::prepareRaw(const MeshLibrary::LayerTarget& target, UpdateType type) {
    const juce::ScopedLock audio(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    auto* expected = repo.get<MeshLibrary>("MeshLibrary").getEffectiveMesh(LayerGroups::GroupIrModeller);
    if (!isCurrentDisplayBinding(target, expected)) {
        return false;
    }
    repo.get<IrModeller>("IrModeller").rasterizerUpdates().update(type);
    return isCurrentDisplayBinding(target, expected);
}

IrModellerGraphicSource::Refresh IrModellerGraphicSource::postUpdate(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) {
    Refresh result;
    MeshInteractionRefresh::Hooks hooks;
    hooks.prepareRaw = [&] {
        result.bindingPrepared = prepareBoundEdit(target, expected);
        return result.bindingPrepared;
    };
    hooks.isCurrentActive = [this] { return repo.get<IrModeller>("IrModeller").willBeEnabled(); };
    hooks.realtime = [this] {
        return repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
    };
    hooks.queueUpdate = [&result] {
        result.sourceIrRequested = true;
        return true;
    };
    MeshInteractionRefresh::postUpdate(hooks);
    return result;
}
