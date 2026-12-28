#pragma once

#include <functional>
#include <vector>

class VertCube;
class Vertex;

// Immediate, quiet retirement of borrowed aliases before an admitted detach.
// Lists contain only the owning delta's affected storage. The callback must not
// mutate storage, prepare, publish, throw or retain the borrowed lists.
using MeshBeforeDetaching = std::function<void(const std::vector<VertCube*>&, const std::vector<Vertex*>&)>;
