#pragma once

#include <functional>
#include <optional>
#include <vector>

class Vertex;

// Original click selection over the caller's admitted cached vertex. Geometry,
// frame preparation and source updates remain with their existing owners.
namespace MeshClickSelection {

struct State {
    std::vector<Vertex*>& selected;
    Vertex*& current;
    bool hiddenDimensions {};
};

struct Hooks {
    std::function<Vertex*()> fallback;
    // These hooks are quiet and retain the admitted storage through return.
    std::function<void()> repaint;
    std::function<void()> refreshBounds;
    std::function<void()> prepareSelectedFrames;
    // May notify foreign observers. False retires the continuation immediately.
    std::function<bool()> prepareFramesAndNotify;
    // Last operation; the core accesses no borrowed state after this callback.
    std::function<void()> updateOpposite;
};

bool toggle(State state, Vertex* vertex, const Hooks& hooks);
// nullopt denotes a retired host continuation; false is a valid logical no-op.
std::optional<bool> apply(State state, bool shift, const Hooks& hooks);

}
