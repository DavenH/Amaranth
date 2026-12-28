#pragma once

#include <memory>
#include <vector>

#include <UI/Presentation/SurfaceOverlayPresentation.h>

#include "PointOverlaySource.h"

namespace CycleQt {

struct SurfaceOverlayProduct {
    std::shared_ptr<const SurfaceOverlayPresentation::Prepared> paths;
    std::shared_ptr<const std::vector<int>> pairCubes;
    int oppositeCube { -1 };
    int pointSizeScale { 1 };
    bool visible {};
    bool tagsVisible {};

    bool operator==(const SurfaceOverlayProduct& other) const {
        return paths == other.paths && pairCubes == other.pairCubes && oppositeCube == other.oppositeCube
                && pointSizeScale == other.pointSizeScale && visible == other.visible && tagsVisible == other.tagsVisible;
    }
};

class SurfaceOverlaySource : public PointOverlaySource {
    Q_OBJECT

public:
    using PointOverlaySource::PointOverlaySource;
    virtual std::shared_ptr<const SurfaceOverlayProduct> surfaceSnapshot() const = 0;
};

}
