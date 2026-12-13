#pragma once

#include "Graph/GraphCompiler.h"

namespace CycleV2 {

void runGraph(GraphExecutionPlan plan, int voices, const std::string& mode,
        const std::string& destination);

}
