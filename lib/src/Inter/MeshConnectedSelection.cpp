#include <set>

#include "MeshConnectedSelection.h"
#include "../Curve/Mesh/VertCube.h"

namespace MeshConnectedSelection {
namespace {

// NOLINTNEXTLINE(misc-no-recursion): Preserve C1's recursive backtracking order.
void loopBacktrack(std::vector<Vertex*>& loop, std::set<Vertex*>& alreadySeen,
                   Vertex* current, int level, int primaryDimension, bool& exitEarly, Counts* work) {
    if (work != nullptr) {
        ++work->loopCalls;
    }
    if (exitEarly || (current == loop[0] && level > 2)) {
        return;
    }
    for (int owner = 0; owner < current->owners.size(); ++owner) {
        if (work != nullptr) {
            ++work->loopOwnerVisits;
        }
        Vertex* vertex = current->owners[owner]->getOtherVertexAlong(primaryDimension, current);
        if (vertex == loop[0] && level > 2) {
            exitEarly = true;
            if (work != nullptr) {
                ++work->closureHits;
            }
            return;
        }
        if (alreadySeen.find(vertex) == alreadySeen.end()) {
            alreadySeen.insert(vertex);
            loop.push_back(vertex);
            loopBacktrack(loop, alreadySeen, vertex, level + 1, primaryDimension, exitEarly, work);
            // Original ancestors continue their owner loops after closure, so
            // an unseen tail may be appended without entering its owners.
            if (!exitEarly) {
                loop.pop_back();
            }
        }
    }
}

// NOLINTNEXTLINE(misc-no-recursion): Preserve C1's recursive owner preorder.
void selectConnected(std::vector<Vertex*>& selected, std::set<Vertex*>& alreadySeen,
                     Vertex* current, int primaryDimension, Counts* work) {
    if (work != nullptr) {
        ++work->connectedCalls;
    }
    alreadySeen.insert(current);
    for (auto* cube : current->owners) {
        if (work != nullptr) {
            ++work->connectedOwnerVisits;
        }
        if (cube == nullptr) {
            continue;
        }
        Vertex* vertex = cube->getOtherVertexAlong(primaryDimension, current);
        if (alreadySeen.find(vertex) == alreadySeen.end()) {
            alreadySeen.insert(vertex);
            selected.push_back(vertex);
            selectConnected(selected, alreadySeen, vertex, primaryDimension, work);
        }
    }
}

}

void selectPrimary(std::vector<Vertex*>& selected, Vertex* current, int primaryDimension, Counts* work) {
    selected.clear();
    if (current == nullptr) {
        return;
    }
    std::set<Vertex*> seen;
    seen.insert(current);
    selected.push_back(current);
    bool exitEarly = false;
    loopBacktrack(selected, seen, current, 0, primaryDimension, exitEarly, work);
    if (selected.size() < 3) {
        if (work != nullptr) {
            ++work->fallbackPasses;
        }
        selected.clear();
        selected.push_back(current);
        std::set<Vertex*> alreadySeen;
        selectConnected(selected, alreadySeen, current, primaryDimension, work);
    }
}

}
