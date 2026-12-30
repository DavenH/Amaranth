#pragma once

#include "Graph/GraphDelta.h"

namespace CycleV2 {

// Only the journal needs to inspect the private, ordered replay payload.
struct JournalDelta {
    static bool changed(const GraphDelta&, const NodeGraph&);
    using Storage = std::vector<std::pair<const void*, size_t>>;
    static void account(Storage&, const GraphDelta&);
    static void account(Storage&, const NodeGraph&);
    static size_t graphBytes(const NodeGraph&);
    static size_t presentationBytes(const PresetPresentation&);
    static var summary(const GraphDelta&, const NodeGraph&, bool forward);
};

}
