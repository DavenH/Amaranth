#pragma once

#include <functional>
#include <optional>

#include "FlatPointTypes.h"
#include "VertexScalarContext.h"

namespace CycleQt {

// Owning paint and existing scalar publication from one quiet installation.
// The guard retains the state's existing lifetime/epoch, never its owner.
struct FlatPointInstallation {
    FlatPointProduct product;
    std::optional<VertexScalarContextPublisher::PreparedReceipt> scalar;
    std::function<bool()> current;
};

}
