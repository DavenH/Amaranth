#pragma once

#include <functional>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

#include "SurfaceEditEffects.h"
#include "VertexScalarContext.h"

namespace CycleQt {

// Captured source policy for one flat point-list owner. Concrete factories keep
// effect operations and publication; the retained state owns cache/source epochs.
struct FlatPointSource {
    enum class PreparationPurpose { Live, AuthoredEdit };

    using Target = MeshLibrary::LayerTarget;
    using Effects = SurfaceEditEffects::Source;
    using ScalarPreparation = std::function<VertexScalarContext::Preparation(bool)>;

    struct Change {
        Target target;
        bool prepared {};
        bool globalRefresh {};
    };

    std::function<bool(const Target&, const Mesh*)> currentBinding;
    std::function<bool(const Target&, const Mesh*)> currentDisplayBinding;
    std::function<Rasterization::SnapshotView()> availableRaw;
    std::function<Effects(const Target&, const Mesh*, PreparationPurpose)> captureEffects;
    std::function<ScalarPreparation(const Effects&)> captureScalarPreparation;
    std::function<void(const Target&)> publishUnprepared;
};

}
