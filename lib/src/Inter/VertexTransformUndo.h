#pragma once

#include <vector>

#include "MeshMembershipTarget.h"
#include "VertexTransformReplay.h"
#include "../Obj/Ref.h"
#include "../Curve/Mesh/VertexCoordinateChange.h"

class Interactor;
class Mesh;

class VertexTransformUndo {
public:
    explicit VertexTransformUndo(Interactor* itr);

    void start();
    // C1 owns rejection recovery here. Common numeric adoption and Qt keep
    // their separate caller-owned rollback contract.
    bool adoptApplied(const VertexValueBatch& packet);
    void commitIfPending();
    void retire(Mesh& mesh, const std::vector<Vertex*>& vertices);
    bool isPending() const { return pending; }

private:
    bool admitted() const;
    bool current() const;
    void clear();
    void stop();

    bool pending {};
    VertexTransformReplay replay;
    MeshMembershipTarget target;
    VertexCoordinateChange change;
    Ref<Interactor> interactor;
    Mesh* mesh {};
};
