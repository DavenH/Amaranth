#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/MeshCubeIndex.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <UI/Presentation/CurveGuideTagPresentation.h>

class Mesh;
class SingletonRepo;
class SynthAudioSource;

namespace CycleQt {

// Captures only completed display publications. The source supplies its binding
// certification; audio/model exclusion protects the remaining legacy cube reads.
class CurveGuideTagCapture final {
public:
    using Prepared = CurveGuideTagPresentation::Prepared;
    using Certifier = std::function<bool(const Mesh*)>;

    explicit CurveGuideTagCapture(SingletonRepo& repo);

    std::shared_ptr<const Prepared> capture(const Rasterization::SnapshotView& snapshot,
            const MeshLibrary::LayerTarget& target, const Certifier& certified, bool force = false);
    void clear();

private:
    bool matchesBinding(const Mesh* mesh, const MeshLibrary::LayerTarget& target) const;
    bool admit(VertCube* cube, const std::vector<VertCube*>& cubes, bool& repaired);

    MeshLibrary& m_library;
    SynthAudioSource& m_audio;
    Mesh* m_mesh {};
    MeshLibrary::LayerTarget m_target;
    Rasterization::SnapshotView m_snapshot;
    MeshCubeIndex m_index;
    std::shared_ptr<const Prepared> m_prepared;
    CurveGuideTagPresentation::Counts m_work;
    std::uint64_t m_indexVisits {};
    std::uint64_t m_cubeLookups {};
};

}
