#include "MeshCubeIndex.h"

std::size_t MeshCubeIndex::rebuild(const std::vector<VertCube*>& cubes) {
    ordinals.clear();
    ordinals.reserve(cubes.size());
    int index {};
    for (auto* cube : cubes) {
        ordinals.emplace(cube, index++);
    }
    return cubes.size();
}

void MeshCubeIndex::clear() {
    ordinals.clear();
}

int MeshCubeIndex::indexOf(VertCube* cube) const {
    const auto found = ordinals.find(cube);
    return found != ordinals.end() ? found->second : -1;
}

int MeshCubeIndex::checkedIndexOf(VertCube* cube, const std::vector<VertCube*>& liveCubes) const {
    const int index = indexOf(cube);
    return cube != nullptr && index >= 0 && static_cast<std::size_t>(index) < liveCubes.size()
            && liveCubes[static_cast<std::size_t>(index)] == cube ? index : -1;
}
