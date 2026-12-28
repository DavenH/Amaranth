#pragma once

#include <functional>

// Optional domain preparation attached to one captured transform target. The
// original history owns its coordinate values; the domain owns table admission.
struct VertexTransformReplay {
    std::function<bool()> valid;
    std::function<void()> prepare;

    bool admitted() const { return !valid || valid(); }
};
