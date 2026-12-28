#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <UI/Presentation/DepthLinePresentation.h>
#include <UI/Presentation/SurfaceOverlayPresentation.h>

class SingletonRepo;

// Resource borrowing and owning depth paths over an already-admitted mesh slice.
// The serialized caller retains topology through prepare; no raw source is prepared.
class MeshDepthLineSource final {
public:
    using Publication = std::shared_ptr<const DepthLinePresentation::Prepared>;
    using SurfacePublication = std::shared_ptr<const SurfaceOverlayPresentation::Prepared>;

    struct Scratch {
        std::optional<int> channel;
        bool applicable {};
    };

    struct Counts {
        std::size_t preparations {};
        std::size_t lineVisits {};
        std::size_t deformedLines {};
        std::size_t producedPathPoints {};
        std::size_t copiedPathPoints {};
        std::size_t guideReads {};
        std::size_t scratchReads {};
        std::size_t copiedInterceptPoints {};
        std::size_t tagPreparations {};
        std::size_t tagDimensionVisits {};
    };

    explicit MeshDepthLineSource(SingletonRepo& repo);
    ~MeshDepthLineSource();
    MeshDepthLineSource(const MeshDepthLineSource&) = delete;
    MeshDepthLineSource& operator=(const MeshDepthLineSource&) = delete;

    // Borrow audio -> calculation -> guides -> optional Scratch envelope data.
    // Cube admission, when supplied, is quiet and borrowed only during this call.
    Publication prepare(const Rasterization::SnapshotView& snapshot, const LinePathPreparation::Context& context,
                        Scratch scratch, const DepthLinePresentation::Visibility& visibility = {},
                        const std::function<bool(VertCube*)>& cubeAdmitted = {});
    SurfacePublication prepareSurface(const std::vector<SimpleIcpt>& pairs,
                        const SurfaceOverlayPresentation::Context& context, Scratch scratch,
                        const std::function<bool(VertCube*)>& cubeAdmitted = {});
    void retire();
    Counts counts() const;
    bool hasScratchDependency() const;
    bool envelopeAffectsDepth(int group) const;
    bool guideAffectsDepth(int channel) const;

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};
