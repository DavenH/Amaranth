#include <algorithm>
#include <vector>

#include "Mesh.h"
#include "MeshVertexCoalescing.h"
#include "Vertex.h"
#include "VertCube.h"
#include "../../Util/CommonEnums.h"

namespace MeshVertexCoalescing {

// Own callback borrows through every rebind and duplicate destruction.
void removeDuplicates(Mesh& mesh, const std::vector<Vertex*>& affectedVertices,
                      const std::vector<VertCube*>& affectedCubes, bool deleteDuplicates,
                      Hooks hooks, Counts* work) { // NOLINT(performance-unnecessary-value-param)
    std::vector<Vertex*> duplicates;
    std::vector<Vertex*> originals;

    for (auto* first : affectedVertices) {
        for (auto* second : affectedVertices) {
            if (first == second) {
                continue;
            }
            if (work != nullptr) {
                ++work->comparisons;
            }
            if (*first == *second) {
                if (std::find(duplicates.begin(), duplicates.end(), first) == duplicates.end()) {
                    originals.push_back(first);
                    duplicates.push_back(second);
                }
            }
        }
    }

    for (auto* cube : affectedCubes) {
        for (std::size_t index = 0; index < duplicates.size(); ++index) {
            if (work != nullptr) {
                ++work->cornerQueries;
            }
            const int corner = cube->indexOf(duplicates[index]);
            if (corner != CommonEnums::Null) {
                cube->setVertex(originals[index], corner);
                if (hooks.rebound) {
                    hooks.rebound(*cube, *originals[index]);
                }
            }
        }
    }

    if (deleteDuplicates) {
        for (auto* duplicate : duplicates) {
            mesh.removeVert(duplicate);
            if (hooks.destroy) {
                hooks.destroy(duplicate);
            } else {
                delete duplicate;
            }
        }
    }

    mesh.validate();
    mesh.removeFreeVerts();
}

}
