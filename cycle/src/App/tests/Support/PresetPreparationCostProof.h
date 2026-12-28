#pragma once

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/MeshOperationDiagnostics.h>

namespace PresetPreparationProof {
    inline void requireMeshDiagnostics() {
        if (!MeshOperationDiagnostics::enabled()) {
            SKIP("Designated preparation cost proof requires AMARANTH_ENABLE_MESH_DIAGNOSTICS=ON");
        }
    }
}
