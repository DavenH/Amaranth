#include <iterator>
#include <unordered_set>
#include <utility>

#include <UI/Presentation/UndoHistoryPresentation.h>

#include "VertexCoordinateEdits.h"

namespace CycleQt {

class VertexCoordinateEdits::Action final : public SessionHistory::Action {
public:
    Action(VertexCoordinateEdits& owner, const Edit& edit) :
            owner (owner)
        ,   edit  (edit) {
    }

    bool isApplied() const override {
        VertexValueBatch packet;
        return targetsCurrent(edit) && edit.change.preparePacket(Direction::Inverse, packet);
    }

    bool perform() override { return replay(Direction::Forward); }
    bool undo() override { return replay(Direction::Inverse); }

private:
    bool replay(Direction direction) {
        if (!targetsCurrent(edit)) {
            return edit.targets.front().skipRetiredReplay;
        }
        if (!edit.change.apply(direction, &owner.counts)) {
            return false;
        }
        owner.replayedTarget = edit.targets.front();
        return true;
    }

    VertexCoordinateEdits& owner;
    const Edit edit;
};

VertexCoordinateEdits::VertexCoordinateEdits(SessionHistory& history) : history(history) {
}

VertexCoordinateEdits::~VertexCoordinateEdits() {
    history.clear();
}

bool VertexCoordinateEdits::begin(Target target, const std::vector<int>& dimensions) {
    std::vector<Binding> bindings;
    bindings.push_back({ std::move(target), dimensions });
    return beginBatch(std::move(bindings));
}

bool VertexCoordinateEdits::beginBatch(std::vector<Binding> bindings) {
    if (history.active()) {
        return false;
    }
    auto admitted = capture(std::move(bindings), {});
    Edit edit;
    if (!admitted || !edit.change.include(admitted->bindings) || !history.begin(*this)) {
        return false;
    }
    edit.targets = std::move(admitted->targets);
    gesture = std::move(edit);
    return true;
}

bool VertexCoordinateEdits::includeBatch(std::vector<Binding> bindings) {
    if (!active()) {
        return false;
    }
    auto admitted = capture(std::move(bindings), *gesture);
    if (!admitted || !gesture->change.include(admitted->bindings)) {
        return false;
    }
    gesture->targets.insert(gesture->targets.end(), std::make_move_iterator(admitted->targets.begin()),
                            std::make_move_iterator(admitted->targets.end()));
    return true;
}

bool VertexCoordinateEdits::adoptApplied(const VertexValueBatch& packet,
                                       const std::function<Target(Vertex*)>& captureTarget) {
    if (!active() || !targetsCurrent(*gesture)) {
        return false;
    }
    struct CapturedTarget {
        Vertex* expected;
        Target target;
    };
    std::vector<CapturedTarget> additions;
    std::unordered_set<Vertex*> captured;
    Target context = gesture->targets.empty() ? Target {} : gesture->targets.front();
    bool hasContext = !gesture->targets.empty();
    for (const auto& write : packet.writes) {
        if (write.vertex == nullptr) {
            return false;
        }
        if (gesture->change.contains(write.vertex) || !captured.insert(write.vertex).second) {
            continue;
        }
        if (!captureTarget) {
            return false;
        }
        auto target = captureTarget(write.vertex);
        if (!hasContext) {
            context = target;
            hasContext = true;
        }
        if (!sameContext(target, context) || target.resolve() != write.vertex) {
            return false;
        }
        additions.push_back({ write.vertex, std::move(target) });
    }
    // Recheck after the capture callbacks, before the common inverse reads points.
    if (!targetsCurrent(*gesture)) {
        return false;
    }
    for (const auto& addition : additions) {
        if (addition.target.resolve() != addition.expected) {
            return false;
        }
    }
    if (!gesture->change.adoptApplied(packet, &counts)) {
        return false;
    }
    // The common accumulator retains first-seen point order. Admit every new
    // identity before it may read a point, and publish its Targets only on success.
    for (auto& addition : additions) {
        gesture->targets.push_back(std::move(addition.target));
    }
    return true;
}

bool VertexCoordinateEdits::sameBinding(const std::optional<MeshLibrary::LayerTarget>& first,
                                       const std::optional<MeshLibrary::LayerTarget>& second) {
    if (first.has_value() != second.has_value()) {
        return false;
    }
    return !first || (first->generation == second->generation && first->slot == second->slot
            && first->group == second->group && first->layer == second->layer);
}

bool VertexCoordinateEdits::sameContext(const Target& target, const Target& context) {
    return target.resolve && target.layer >= 0 && target.index >= 0 && target.layer == context.layer
            && target.skipRetiredReplay == context.skipRetiredReplay && sameBinding(target.binding, context.binding)
            && (!target.binding || (target.binding->group >= 0 && target.binding->layer == target.layer));
}

std::optional<VertexCoordinateEdits::Admission> VertexCoordinateEdits::capture(
        std::vector<Binding> bindings, const Edit& existing) {
    if (!targetsCurrent(existing)) {
        return std::nullopt;
    }
    const Target context = !existing.targets.empty() ? existing.targets.front()
            : !bindings.empty() ? bindings.front().target : Target {};
    Admission admitted;
    admitted.targets.reserve(bindings.size());
    admitted.bindings.reserve(bindings.size());
    for (auto& binding : bindings) {
        auto& target = binding.target;
        if (!sameContext(target, context)) {
            return std::nullopt;
        }
        auto* vertex = target.resolve();
        if (vertex == nullptr) {
            return std::nullopt;
        }
        admitted.bindings.push_back({ vertex, std::move(binding.dimensions) });
        admitted.targets.push_back(std::move(target));
    }
    return targetsCurrent(existing) && targetsCurrent(admitted)
            ? std::optional<Admission>(std::move(admitted)) : std::nullopt;
}

bool VertexCoordinateEdits::update(const std::vector<VertexValueDelta>& movement) {
    return updateBatch({ movement });
}

bool VertexCoordinateEdits::updateBatch(const Movement& movement) {
    return active() && targetsCurrent(*gesture) && gesture->change.update(movement, &counts);
}

bool VertexCoordinateEdits::commit() {
    if (!active() || !targetsCurrent(*gesture)) {
        return false;
    }
    std::unique_ptr<SessionHistory::Action> action;
    if (changed()) {
        action = std::make_unique<Action>(*this, *gesture);
    }
    if (!history.commit(*this, std::move(action), UndoHistoryPresentation::transformVertices)) {
        return false;
    }
    gesture.reset();
    return true;
}

bool VertexCoordinateEdits::cancel() {
    if (!active()) {
        return false;
    }
    const auto cancelled = *gesture;
    const bool current = targetsCurrent(cancelled);
    const bool moved = changed();
    abandon();
    return current && (!moved || cancelled.change.apply(Direction::Inverse, &counts));
}

void VertexCoordinateEdits::abandon(bool preserveModified) {
    if (preserveModified && changed()) {
        history.markModified();
    }
    history.end(*this);
    gesture.reset();
}

bool VertexCoordinateEdits::targetsCurrent(const Edit& edit) {
    if (edit.targets.size() != edit.change.pointCount()) {
        return false;
    }
    const auto& entries = edit.change.entries();
    for (std::size_t index = 0; index < edit.targets.size(); ++index) {
        const auto& target = edit.targets[index];
        if (!target.resolve || target.resolve() != entries[index].vertex) {
            return false;
        }
    }
    return true;
}

bool VertexCoordinateEdits::targetsCurrent(const Admission& admitted) {
    if (admitted.targets.size() != admitted.bindings.size()) {
        return false;
    }
    for (std::size_t index = 0; index < admitted.targets.size(); ++index) {
        const auto& target = admitted.targets[index];
        if (!target.resolve || target.resolve() != admitted.bindings[index].vertex) {
            return false;
        }
    }
    return true;
}

std::optional<VertexCoordinateEdits::Target> VertexCoordinateEdits::takeReplayedTarget() {
    return std::exchange(replayedTarget, std::nullopt);
}

bool VertexCoordinateEdits::changed() const {
    return active() && gesture->change.changed();
}

void VertexCoordinateEdits::retire() {
    cancel();
    gesture.reset();
    replayedTarget.reset();
}

}
