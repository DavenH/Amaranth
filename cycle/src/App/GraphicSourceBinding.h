#pragma once

#include <App/MeshLibrary.h>

namespace GraphicSourceBinding {

inline bool isCurrentEffective(MeshLibrary& library, const MeshLibrary::LayerTarget& target,
                               const Mesh* expected) {
    return expected != nullptr && library.isCurrentLayerTarget(target)
            && library.getEffectiveMesh(target.group) == expected;
}

inline bool isCurrentDurable(MeshLibrary& library, const MeshLibrary::LayerTarget& target,
                             const Mesh* expected) {
    return isCurrentEffective(library, target, expected) && library.getCurrentMesh(target.group) == expected;
}

// Source services supply their selected group and current rasterizer binding.
// Resource readiness remains with the settled producer, independently of storage.
template<class Bound>
bool isPreparedCurrent(MeshLibrary& library, const MeshLibrary::LayerTarget& target,
                       const Mesh* expected, const Bound& bound) {
    return isCurrentEffective(library, target, expected) && bound() == expected;
}

}
