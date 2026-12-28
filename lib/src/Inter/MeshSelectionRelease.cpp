#include "MeshSelectionRelease.h"

namespace MeshSelectionRelease {
namespace {

bool run(const std::function<bool()>& step) {
    return !step || step();
}

}

bool prepare(bool hasSelection, const Hooks& hooks) {
    return !hasSelection || (run(hooks.prepareSelectedFrames)
            && run(hooks.focus) && run(hooks.refreshBounds));
}

}
