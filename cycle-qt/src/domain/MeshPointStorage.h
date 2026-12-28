#pragma once

#include <cstddef>
#include <unordered_map>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/MeshCubeIndex.h>

#include "MeshPointHoverView.h"
#include "VertexCoordinateEdits.h"

namespace CycleQt {

// Vertex ordinals and checked coordinate targets for one prepared mesh storage.
// Concrete sources own binding/retirement; the cube index is borrowed unchanged.
class MeshPointStorage final {
public:
    MeshPointStorage(MeshLibrary& library, const MeshCubeIndex& cubes);
    MeshPointStorage(const MeshPointStorage&) = delete;
    MeshPointStorage& operator=(const MeshPointStorage&) = delete;

    std::size_t rebuildVertices(Mesh* mesh);
    void clear();
    [[nodiscard]] int indexOf(Vertex* vertex) const;
    [[nodiscard]] int cubeIndexOf(VertCube* cube) const;
    // Borrowed callbacks are consumed by one serialized context-capture call.
    [[nodiscard]] MeshPointStorageView view(const MeshLibrary::LayerTarget& target, Mesh* expected) const;
    [[nodiscard]] VertexCoordinateEdits::Target captureCoordinateTarget(
            const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex) const;

private:
    [[nodiscard]] bool current(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;

    juce::WeakReference<MeshLibrary> library;
    const MeshCubeIndex& cubes;
    Mesh* indexedMesh {};
    std::unordered_map<Vertex*, int> indices;
};

}
