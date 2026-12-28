#include <Curve/Mesh/Mesh.h>

#include "MeshPointStorage.h"

namespace CycleQt {

MeshPointStorage::MeshPointStorage(MeshLibrary& library, const MeshCubeIndex& cubes) :
        library (&library)
    ,   cubes   (cubes) {
}

std::size_t MeshPointStorage::rebuildVertices(Mesh* mesh) {
    clear();
    indexedMesh = mesh;
    if (mesh == nullptr) {
        return 0;
    }
    indices.reserve(mesh->getVerts().size());
    int index {};
    for (auto* vertex : mesh->getVerts()) {
        indices.emplace(vertex, index++);
    }
    return mesh->getVerts().size();
}

void MeshPointStorage::clear() {
    indexedMesh = nullptr;
    indices.clear();
}

int MeshPointStorage::indexOf(Vertex* vertex) const {
    const auto found = indices.find(vertex);
    return found != indices.end() ? found->second : -1;
}

int MeshPointStorage::cubeIndexOf(VertCube* cube) const { return cubes.indexOf(cube); }

bool MeshPointStorage::current(const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    const auto* live = library.get();
    return live != nullptr && indexedMesh == expected && live->isCurrentEditableMesh(target, expected);
}

MeshPointStorageView MeshPointStorage::view(const MeshLibrary::LayerTarget& target, Mesh* expected) const {
    if (!current(target, expected)) {
        return {};
    }
    return { target, expected, [this](Vertex* vertex) { return indexOf(vertex); },
             [this](VertCube* cube) { return cubeIndexOf(cube); } };
}

VertexCoordinateEdits::Target MeshPointStorage::captureCoordinateTarget(
        const MeshLibrary::LayerTarget& target, Mesh* expected, Vertex* vertex) const {
    auto* live = library.get();
    const int index = indexOf(vertex);
    if (!current(target, expected) || index < 0 || live->resolveVertexTarget(target, index, vertex) != vertex) {
        return {};
    }
    return { [storage = library, target, index, vertex] {
        auto* live = storage.get();
        return live != nullptr ? live->resolveVertexTarget(target, index, vertex) : nullptr;
    }, target.layer, index, true, target };
}

}
