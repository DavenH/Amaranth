#pragma once

#include <functional>

// The original selected-frame, focus and bounds phase before committing a
// selection release. Admission, numeric completion and source effects stay
// with the caller.
namespace MeshSelectionRelease {

struct Hooks {
    std::function<bool()> prepareSelectedFrames;
    std::function<bool()> focus;
    std::function<bool()> refreshBounds;
};

// A false callback retires the sequence before any subsequent phase.
bool prepare(bool hasSelection, const Hooks& hooks);

}
