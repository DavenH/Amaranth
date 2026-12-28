#include <App/MeshLibrary.h>
#include <Curve/GuideCurveMesh.h>

#include "CycleEffectMeshDefaults.h"
#include "CycleMeshLibraryConfig.h"
#include "CycleMeshSeed.h"

const std::array<CycleMeshSeed::Envelope, 3>& CycleMeshSeed::initialEnvelopes() {
    static constexpr std::array<Envelope, 3> envelopes {{
        { LayerGroups::GroupVolume, CycleEnvelopeDefaults::Kind::Volume },
        { LayerGroups::GroupPitch, CycleEnvelopeDefaults::Kind::Pitch },
        { LayerGroups::GroupScratch, CycleEnvelopeDefaults::Kind::Scratch }
    }};
    return envelopes;
}

bool CycleMeshSeed::seedIfEmpty(MeshLibrary& library) {
    if (library.getNumGroups() > 0) {
        return false;
    }

    CycleMeshLibraryConfig::configure(library);
    library.addGroup(MeshLibrary::TypeEnvelope);
    library.addGroup(MeshLibrary::TypeEnvelope);
    library.addGroup(MeshLibrary::TypeEnvelope);
    library.addGroup(MeshLibrary::TypeMesh);
    library.addGroup(MeshLibrary::TypeMesh);
    library.addGroup(MeshLibrary::TypeMesh);
    library.addGroup(MeshLibrary::TypeMesh);
    library.addGroup(MeshLibrary::TypeEnvelope);
    library.addGroup(MeshLibrary::TypeMesh);
    library.addGroup(MeshLibrary::TypeMesh);
    library.addGroup(MeshLibrary::TypeMesh);

    library.addLayer(LayerGroups::GroupVolume);
    library.addLayer(LayerGroups::GroupPitch);
    library.addLayer(LayerGroups::GroupScratch);
    library.addLayer(LayerGroups::GroupGuideCurve);
    library.addLayer(LayerGroups::GroupTime);
    library.addLayer(LayerGroups::GroupSpect);
    library.addLayer(LayerGroups::GroupPhase);
    library.addLayer(LayerGroups::GroupWavePitch);
    library.addLayer(LayerGroups::GroupWaveshaper);
    library.addLayer(LayerGroups::GroupIrModeller);

    GuideCurveMesh::initialiseIfNeeded(library.getCurrentMesh(LayerGroups::GroupGuideCurve));
    CycleEffectMeshDefaults::initialiseWaveshaperIfNeeded(library.getCurrentMesh(LayerGroups::GroupWaveshaper));
    CycleEffectMeshDefaults::initialiseIrModellerIfNeeded(library.getCurrentMesh(LayerGroups::GroupIrModeller));
    return true;
}
