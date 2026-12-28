#include <JuceHeader.h>

#include <Definitions.h>
#include <App/SingletonRepo.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Curve/Mesh/Mesh.h>
#include <Inter/EnvelopeInter2D.h>

#include "MeshDefaults.h"
#include "CycleEnvelopeDefaults.h"
#include "CycleEffectMeshDefaults.h"
#include "EnvRasterizerServices.h"
#include "../Util/CycleEnums.h"

namespace {
    EnvRasterizer* getEnvelopeRasterizer(SingletonRepo* repo, int layerType) {
        switch (layerType) {
            case LayerGroups::GroupVolume:  return &repo->get<EnvVolumeRast>("EnvVolumeRast").get();
            case LayerGroups::GroupPitch:   return &repo->get<EnvPitchRast>("EnvPitchRast").get();
            case LayerGroups::GroupScratch: return &repo->get<EnvScratchRast>("EnvScratchRast").get();
            default:                        return nullptr;
        }
    }

    void initEnvelopeMesh(
            SingletonRepo* repo, int layerType, EnvelopeMesh* mesh, CycleEnvelopeDefaults::Kind kind) {
        if (!CycleEnvelopeDefaults::needsInitialisation(mesh)) {
            return;
        }

        auto& interactor = repo->get<EnvelopeInter2D>("EnvelopeInter2D");
        EnvRasterizer* rast = getEnvelopeRasterizer(repo, layerType);

        if (rast == nullptr) {
            return;
        }

        int originalEnv = getSetting(CurrentEnvGroup);
        int originalLayerType = interactor.layerType;
        bool originalCollision = getSetting(CollisionDetection);
        bool originalSuspendUndo = interactor.suspendUndo;
        EnvRasterizer* originalRast = interactor.getRast(originalEnv);

        rast->setMesh(mesh);
        rast->setDims(interactor.dims);
        rast->setMode(EnvRasterizer::NormalState);
        interactor.setRasterizer(rast);
        interactor.layerType = layerType;
        interactor.suspendUndo = true;

        rast->setCalcDepthDimensions(false);
        rast->update(Update);

        getSetting(CollisionDetection) = false;
        getSetting(CurrentEnvGroup) = layerType;

        CycleEnvelopeDefaults::initialiseIfNeeded(mesh, kind,
                [&interactor](float startTime, float phase, float amplitude, float curve) {
                    return interactor.addNewCube(startTime, phase, amplitude, curve);
                });

        interactor.resetState();
        interactor.suspendUndo = originalSuspendUndo;
        getSetting(CollisionDetection) = originalCollision;

        rast->update(Update);
        rast->setCalcDepthDimensions(true);

        getSetting(CurrentEnvGroup) = originalEnv;
        interactor.layerType = originalLayerType;

        interactor.setRasterizer(originalRast);
    }
}

void MeshDefaults::initialiseIfNeeded(SingletonRepo* repo, int layerType, Mesh* mesh) {
    // TODO(daven): This legacy Cycle mesh bootstrap is application-specific and
    // should move behind an explicit app extension hook instead of being invoked
    // ad hoc from startup/UI code.
    switch (layerType) {
        case LayerGroups::GroupVolume:
            initEnvelopeMesh(repo, layerType, dynamic_cast<EnvelopeMesh*>(mesh), CycleEnvelopeDefaults::Kind::Volume);
            break;
        case LayerGroups::GroupPitch:
            initEnvelopeMesh(repo, layerType, dynamic_cast<EnvelopeMesh*>(mesh), CycleEnvelopeDefaults::Kind::Pitch);
            break;
        case LayerGroups::GroupScratch:
            initEnvelopeMesh(repo, layerType, dynamic_cast<EnvelopeMesh*>(mesh), CycleEnvelopeDefaults::Kind::Scratch);
            break;
        case LayerGroups::GroupGuideCurve: GuideCurveMesh::initialiseIfNeeded(mesh); break;
        case LayerGroups::GroupWaveshaper: CycleEffectMeshDefaults::initialiseWaveshaperIfNeeded(mesh); break;
        case LayerGroups::GroupIrModeller: CycleEffectMeshDefaults::initialiseIrModellerIfNeeded(mesh); break;
        default: break;
    }
}

void MeshDefaults::migrateLegacyPaddingIfNeeded(SingletonRepo* repo, int layerType, Mesh* mesh) {
    juce::ignoreUnused(repo);
    if (mesh == nullptr || mesh->getNumVerts() == 0) {
        return;
    }
    switch (layerType) {
        case LayerGroups::GroupGuideCurve:
            GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh);
            break;
        case LayerGroups::GroupWaveshaper:
            CycleEffectMeshDefaults::migrateWaveshaperPaddingIfNeeded(mesh);
            break;
        case LayerGroups::GroupIrModeller:
            CycleEffectMeshDefaults::migrateIrModellerPaddingIfNeeded(mesh);
            break;
        default:
            break;
    }
}
