#pragma once

#include <cstddef>
#include <functional>
#include <vector>

class Mesh;
class Vertex;
class VertCube;

// Original surface-cut/glue duplicate policy. Hosts translate history and
// temporary allocation ownership; matching, rewiring and cleanup stay here.
namespace MeshVertexCoalescing {

struct Counts {
    std::size_t comparisons {};
    std::size_t cornerQueries {};
};

struct Hooks {
    std::function<void(VertCube&, Vertex&)> rebound;
    std::function<void(Vertex*)> destroy;
};

void removeDuplicates(Mesh& mesh, const std::vector<Vertex*>& affectedVertices,
                      const std::vector<VertCube*>& affectedCubes, bool deleteDuplicates,
                      Hooks hooks = {}, Counts* work = nullptr);

}
