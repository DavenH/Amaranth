#pragma once

class Mesh;

namespace CycleEffectMeshDefaults {
    void initialiseWaveshaperIfNeeded(Mesh* mesh);
    void initialiseIrModellerIfNeeded(Mesh* mesh);
    void migrateWaveshaperPaddingIfNeeded(Mesh* mesh);
    void migrateIrModellerPaddingIfNeeded(Mesh* mesh);
}
