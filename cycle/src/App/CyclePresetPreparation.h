#pragma once

class SingletonRepo;

// Serialized control-thread phases; callers retain their original UI interleaving,
// suspension/locks, document notifications and eventual source activation.
class CyclePresetPreparation final {
public:
    enum class MissingEffectMesh { PreserveBinding, ClearBinding };

    explicit CyclePresetPreparation(SingletonRepo& repo);

    void migrateEffectMeshPadding();
    void prepareVoices();
    void validateScratchRoutes();
    void prepareEffectMeshes(MissingEffectMesh missing = MissingEffectMesh::PreserveBinding);
    void prepareSamplePitchPeriods();
    void rebuildLayerDependencies();

private:
    SingletonRepo& repo;
};
