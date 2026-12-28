#pragma once

#include <functional>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/Vertex2.h>

namespace CycleQt {

// Borrowed control-path identity and current pointer for linked authored views.
// Validity describes the admitted source, independently of physical input feedback.
struct MeshPointHoverView {
    MeshLibrary::LayerTarget target;
    const Mesh* expectedMesh {};
    int cubeIndex { -1 };
    Vertex2 pointer;
    bool valid {};
    Vertex* vertex {};
};

// Borrowed only for one serialized context-capture call. The owning point
// domain certifies the binding before lending its existing index product.
// These lookups must not be retained in toolkit or captured edit products.
struct MeshPointStorageView {
    MeshLibrary::LayerTarget target;
    Mesh* mesh {};
    std::function<int(Vertex*)> vertexIndex;
    std::function<int(VertCube*)> cubeIndex;
};

}
