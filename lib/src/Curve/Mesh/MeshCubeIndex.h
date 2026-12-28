#pragma once

#include <cstddef>
#include <unordered_map>
#include <vector>

class VertCube;

// Pointer-to-ordinal storage facts only; callers own binding and lifetime policy.
class MeshCubeIndex final {
public:
    std::size_t rebuild(const std::vector<VertCube*>& cubes);
    void clear();
    int indexOf(VertCube* cube) const;
    int checkedIndexOf(VertCube* cube, const std::vector<VertCube*>& liveCubes) const;

private:
    std::unordered_map<VertCube*, int> ordinals;
};
