#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>

#include "CyclePresetPreparation.h"
#include "CycleEffectMeshDefaults.h"
#include "CycleLayerGroups.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Audio/SynthAudioSource.h"
#include "../Util/CycleEnums.h"

CyclePresetPreparation::CyclePresetPreparation(SingletonRepo& repo) : repo(repo) {
}

void CyclePresetPreparation::migrateEffectMeshPadding() {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    for (auto& layer : library.getLayerGroup(LayerGroups::GroupWaveshaper).layers) {
        CycleEffectMeshDefaults::migrateWaveshaperPaddingIfNeeded(layer.mesh);
    }
    for (auto& layer : library.getLayerGroup(LayerGroups::GroupIrModeller).layers) {
        CycleEffectMeshDefaults::migrateIrModellerPaddingIfNeeded(layer.mesh);
    }
}

void CyclePresetPreparation::prepareVoices() {
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    source.setEnvelopeMeshes(true);
    source.enablementChanged();
    source.controlFreqChanged();
    source.setPendingGlobalChange();
    source.setPendingModRoute();
    source.updateTempoScale();
    source.prepNewVoice();
}

void CyclePresetPreparation::validateScratchRoutes() {
    auto& layers = repo.get<OscillatorLayerState>("OscillatorLayerState");
    layers.validateSpectralScratchChannels();
    layers.validateTimeScratchChannels();
}

void CyclePresetPreparation::prepareEffectMeshes(MissingEffectMesh missing) {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto* irMesh = library.getCurrentMesh(LayerGroups::GroupIrModeller);
    if (irMesh != nullptr || missing == MissingEffectMesh::ClearBinding) {
        source.getIrModeller().setMeshAndUpdate(irMesh);
    }
    auto* waveshaperMesh = library.getCurrentMesh(LayerGroups::GroupWaveshaper);
    if (waveshaperMesh != nullptr || missing == MissingEffectMesh::ClearBinding) {
        source.getWaveshaper().setMeshAndUpdate(waveshaperMesh);
    }
    source.getIrModeller().updateDspSync();
    source.getWaveshaper().updateDspSync();
}

void CyclePresetPreparation::prepareSamplePitchPeriods() {
    if (!repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::WaveLoaded)) {
        return;
    }
    auto& samples = repo.get<Multisample>("Multisample");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    for (int index = 0; index < samples.size(); ++index) {
        if (auto* sample = samples.getSampleAt(index)) {
            auto& rasterizer = repo.get<FXRasterizer>("EnvWavePitchRast");
            sample->createPeriodsFromEnv(library, &rasterizer);
        }
    }
    samples.performUpdate(Update);
}

void CyclePresetPreparation::rebuildLayerDependencies() {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    library.layerChanged(LayerGroups::GroupScratch, -1);
    library.layerChanged(LayerGroups::GroupGuideCurve, -1);
}
