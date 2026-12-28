#include "Support/PresetPreparationCostProof.h"

TEST_CASE("Preparation cost proof never accepts disabled mesh counters",
          "[cycle][preset-preparation-cost-guard]") {
    PresetPreparationProof::requireMeshDiagnostics();
    REQUIRE(MeshOperationDiagnostics::enabled());
}
