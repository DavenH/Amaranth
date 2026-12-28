#pragma once

#include <cstdint>
#include <optional>

#include <App/CycleMorphDocument.h>
#include <App/MeshLibrary.h>

namespace CycleQt {

// Record original source callbacks in event order while canonical work settles.
// Later refreshes retain the seed choice while replacing the projection lifecycle.
class AuthoredSourceIntent final {
public:
    enum class Seed { None, PrimaryPosition, LayerSelection };
    enum class Projection { CrossSection, PrimaryPosition, LayerSelection, EffectiveBinding, EstablishedState };

    struct EstablishedState {
        // Pointer identity only. The source still admits live storage after the
        // coordinator's completed input round; this receipt never owns a mesh.
        MeshLibrary::LayerTarget target;
        const Mesh* expected {};
        std::uint64_t inputRevision {};

        bool completed(std::uint64_t revision) const { return revision > inputRevision; }
    };

    struct Pending {
        Seed seed { Seed::None };
        Projection projection { Projection::CrossSection };
        std::optional<EstablishedState> established;
    };

    explicit AuthoredSourceIntent(const CycleMorphDocument::Snapshot& morph);

    void restored(const CycleMorphDocument::Snapshot& morph);
    void morphChanged(const CycleMorphDocument::Snapshot& morph);
    void playbackPositionPublished();
    void layerSelected();
    void sourceChanged();
    void effectiveBindingChanged();
    void processingStageChanged(EstablishedState state);
    Pending take();

private:
    CycleMorphDocument::Snapshot m_morph;
    Pending m_pending;
    bool m_projectionPending { true };
};

}
