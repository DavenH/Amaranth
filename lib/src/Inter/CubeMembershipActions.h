#pragma once

#include <memory>

#include "MeshMembershipChange.h"

class Interactor;
class MeshCubeInsertion;
class MeshRemovalOperation;

// C1's two queued preparation roles share one quiet storage inverse.
namespace CubeMembershipActions {
    bool adopt(Interactor& interactor, MeshMembershipChange change);
    bool adopt(Interactor& interactor, std::shared_ptr<MeshCubeInsertion> insertion);
    bool apply(Interactor& interactor, MeshRemovalOperation removal);
}
