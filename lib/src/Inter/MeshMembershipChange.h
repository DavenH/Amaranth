#pragma once

#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>
#include <variant>

#include "MeshRemovalOperation.h"
#include "SurfaceAxeOperation.h"
#include "SurfaceExtrusion.h"
#include "../Curve/Mesh/MeshCubeInsertion.h"
#include "../Curve/Mesh/MeshCubeReplacement.h"

// Shared inverse dispatch and immutable presentation facts for mesh membership.
// The owning deltas retain geometry; hosts retain admission, locks and history.
class MeshMembershipChange final {
public:
    struct ReplayCounts {
        SurfaceExtrusion::Counts extrusion;
        MeshSurfaceConnection::Counts connection;
        MeshSurfaceNoHit::Counts noHit;
        MeshSurfaceCut::Counts cut;
        MeshCubeRemovalPlan::Counts removal;
    };

    struct HistoryFacts {
        // Original action label count; composed operations need not use net geometry.
        std::ptrdiff_t vertexDifference {};
        bool vertexRemoval {};
        bool vertexPublication {};
        bool preserveInitialSelection {};
        const char* transaction {};
    };

    struct ReplayFacts {
        // Range replacement retains its original replay removal phase even when net-positive.
        bool removal {};
        bool replacement {};
    };

private:
    using Operation = std::variant<std::shared_ptr<MeshCubeInsertion>, std::shared_ptr<MeshRemovalOperation>,
                                   std::shared_ptr<SurfaceAxeOperation>, std::shared_ptr<MeshSurfaceConnection>,
                                   std::shared_ptr<SurfaceExtrusion>, std::shared_ptr<MeshCubeReplacement>>;

    struct Metadata {
        HistoryFacts history;
        ReplayFacts replay;
        const char* description { "" };
    };

public:
    template<class Delta, std::enable_if_t<std::is_constructible_v<Operation, std::shared_ptr<Delta>>, int> = 0>
    MeshMembershipChange(std::shared_ptr<Delta> delta) :
            operation (std::move(delta))
        ,   metadata  (describe(operation)) {
    }

    bool isApplied(const Mesh& mesh) const;
    bool canWrite(const Mesh& mesh, bool forward) const;
    bool write(Mesh& mesh, bool forward, const MeshBeforeDetaching& detaching = {}, ReplayCounts* work = nullptr) const;
    const HistoryFacts& historyFacts() const { return metadata.history; }
    const ReplayFacts& replayFacts() const { return metadata.replay; }
    const char* description() const { return metadata.description; }

private:
    static Metadata describe(const Operation& operation);

    Operation operation;
    Metadata metadata;
};
