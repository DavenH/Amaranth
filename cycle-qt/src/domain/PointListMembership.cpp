#include <utility>

#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>
#include <UI/Presentation/UndoHistoryPresentation.h>

#include "PointListMembership.h"

namespace CycleQt {

struct PointListMembership::Lifetime {
    PointListMembership* owner {};
};

class PointListMembership::Action final : public SessionHistory::Action {
public:
    Action(std::shared_ptr<Lifetime> lifetime, Binding binding, std::shared_ptr<PointListMutation> delta) :
            lifetime (std::move(lifetime))
        ,   binding  (binding)
        ,   delta    (std::move(delta)) {
    }

    [[nodiscard]] bool isApplied() const override {
        auto* owner = lifetime->owner;
        if (owner == nullptr) {
            return false;
        }
        const juce::ScopedLock audio(owner->audio);
        const juce::ScopedLock storage(owner->library.getLock());
        const auto* mesh = owner->resolve(binding);
        return mesh != nullptr && delta->isApplied(*mesh);
    }

    bool perform() override { return replay(true); }
    bool undo() override { return replay(false); }

private:
    bool replay(bool forward) {
        const auto held = lifetime;
        const auto capturedBinding = binding;
        const auto capturedDelta = delta;
        auto* owner = held->owner;
        if (owner == nullptr) {
            return true;
        }
        const auto operation = owner->history.operation();
        owner = held->owner;
        if (owner == nullptr) {
            return true;
        }
        if (!operation.valid() || owner->history.active()) {
            return false;
        }
        {
            const juce::ScopedLock audio(owner->audio);
            const juce::ScopedLock storage(owner->library.getLock());
            const auto* mesh = owner->resolve(capturedBinding);
            if (mesh == nullptr) {
                return true;
            }
            if (!(forward ? capturedDelta->canRedo(*mesh) : capturedDelta->canUndo(*mesh))) {
                return false;
            }
        }
        const auto before = owner->before;
        const bool accepted = !before || before(capturedBinding, capturedDelta->kind(), forward, false);
        owner = held->owner;
        if (owner == nullptr) {
            return true;
        }
        if (!accepted || !operation.valid() || owner->history.active()) {
            return false;
        }
        {
            const juce::ScopedLock audio(owner->audio);
            const juce::ScopedLock storage(owner->library.getLock());
            auto* mesh = owner->resolve(capturedBinding);
            if (mesh == nullptr) {
                return true;
            }
            if (!(forward ? capturedDelta->redo(*mesh) : capturedDelta->undo(*mesh))) {
                return false;
            }
            owner->clearSelection(capturedBinding);
            owner->replayed = capturedBinding;
        }
        return true;
    }

    std::shared_ptr<Lifetime> lifetime;
    const Binding binding;
    std::shared_ptr<PointListMutation> delta;
};

PointListMembership::PointListMembership(SingletonRepo& repo, SessionHistory& history, int group, Before before) :
        library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   audio    (repo.get<SynthAudioSource>("SynthAudioSource").getLock())
    ,   history  (history)
    ,   group    (group)
    ,   before   (std::move(before))
    ,   lifetime (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

PointListMembership::~PointListMembership() {
    lifetime->owner = nullptr;
    history.clear();
}

Mesh* PointListMembership::resolve(const Binding& binding) const {
    if (binding.target.group != group || binding.mesh == nullptr || !library.isLayerTarget(binding.target)) {
        return nullptr;
    }
    auto* mesh = library.getMesh(binding.target.group, binding.target.layer);
    return mesh == binding.mesh ? mesh : nullptr;
}

bool PointListMembership::current(const Binding& binding) const {
    return binding.target.group == group && library.isCurrentEditableMesh(binding.target, binding.mesh);
}

void PointListMembership::clearSelection(const Binding& binding) {
    if (library.isCurrentLayerTarget(binding.target)) {
        library.getSelectedByType(binding.target.group).clear();
    }
}

bool PointListMembership::record(const Binding& binding, PointListMutation mutation,
                               const SessionHistory::Operation& operation, const Admission& admission) {
    const auto held = lifetime;
    if (!operation.valid() || !history.begin(*this)) {
        return false;
    }
    auto delta = std::make_shared<PointListMutation>(std::move(mutation));
    const auto callback = before;
    const bool acceptedBefore = !callback || callback(binding, delta->kind(), true, true);
    auto* owner = held->owner;
    if (owner == nullptr || !operation.valid()) {
        return false;
    }
    if (!acceptedBefore || (admission && !admission()) || !owner->history.active()) {
        owner->history.end(*owner);
        return false;
    }
    {
        const juce::ScopedLock audio(owner->audio);
        const juce::ScopedLock storage(owner->library.getLock());
        owner->pending = owner->current(binding) && delta->redo(*binding.mesh);
    }
    if (!owner->pending) {
        owner->history.end(*owner);
        return false;
    }
    const auto description = UndoHistoryPresentation::pointList(delta->kind(), delta->affected().size());
    const bool accepted = owner->history.commit(*owner, std::make_unique<Action>(held, binding, delta), description);
    owner = held->owner;
    if (owner == nullptr || !operation.valid()) {
        return false;
    }
    owner->pending = false;
    if (!accepted) {
        {
            const juce::ScopedLock audio(owner->audio);
            const juce::ScopedLock storage(owner->library.getLock());
            if (auto* mesh = owner->resolve(binding)) {
                delta->undo(*mesh);
            }
        }
        owner->history.end(*owner);
        return false;
    }
    if (owner->history.active()) {
        return false;
    }
    {
        const juce::ScopedLock audio(owner->audio);
        const juce::ScopedLock storage(owner->library.getLock());
        owner->clearSelection(binding);
    }
    return operation.valid();
}

std::optional<PointListMembership::Created> PointListMembership::append(
        const Binding& binding, float phase, float amplitude) {
    const auto held = lifetime;
    const auto operation = history.operation();
    auto* owner = held->owner;
    if (owner == nullptr || !operation.valid() || owner->history.active()) {
        return std::nullopt;
    }
    std::optional<PointListMutation> mutation;
    Created created;
    {
        const juce::ScopedLock audio(owner->audio);
        const juce::ScopedLock storage(owner->library.getLock());
        if (!owner->current(binding)) {
            return std::nullopt;
        }
        auto vertex = std::make_unique<Vertex>(phase, amplitude);
        vertex->values[Vertex::Curve] = 0.f;
        created = { vertex.get(), binding.mesh->getNumVerts() };
        mutation = PointListMutation::prepareAppend(*binding.mesh, std::move(vertex));
    }
    if (!mutation || !owner->record(binding, std::move(*mutation), operation)) {
        return std::nullopt;
    }
    owner = held->owner;
    if (owner == nullptr || !operation.valid()) {
        return std::nullopt;
    }
    {
        const juce::ScopedLock audio(owner->audio);
        const juce::ScopedLock storage(owner->library.getLock());
        if (!owner->current(binding)) {
            return std::nullopt;
        }
        owner->library.getSelectedByType(binding.target.group).push_back(created.vertex);
    }
    return created;
}

bool PointListMembership::eraseSelected(const Binding& binding) {
    const auto held = lifetime;
    const auto operation = history.operation();
    auto* owner = held->owner;
    if (owner == nullptr || !operation.valid() || owner->history.active()) {
        return false;
    }
    std::optional<PointListMutation> mutation;
    {
        const juce::ScopedLock audio(owner->audio);
        const juce::ScopedLock storage(owner->library.getLock());
        if (!owner->current(binding)) {
            return false;
        }
        mutation = PointListMutation::prepareErase(*binding.mesh, owner->library.getSelectedByType(binding.target.group));
    }
    return mutation && owner->record(binding, std::move(*mutation), operation);
}

bool PointListMembership::replaceRange(const Binding& binding, float phaseStart, float phaseEnd,
                                       std::vector<std::unique_ptr<Vertex>> replacements, const Admission& admission) {
    const auto held = lifetime;
    const auto operation = history.operation();
    auto* owner = held->owner;
    if (owner == nullptr || !operation.valid() || (admission && !admission()) || owner->history.active()) {
        return false;
    }
    std::optional<PointListMutation> mutation;
    {
        const juce::ScopedLock audio(owner->audio);
        const juce::ScopedLock storage(owner->library.getLock());
        if (!owner->current(binding)) {
            return false;
        }
        mutation = PointListMutation::prepareReplaceRange(
                *binding.mesh, phaseStart, phaseEnd, std::move(replacements));
    }
    return mutation && owner->record(binding, std::move(*mutation), operation, admission);
}

std::optional<PointListMembership::Binding> PointListMembership::takeReplayedTarget() {
    return std::exchange(replayed, std::nullopt);
}

bool PointListMembership::changed() const { return pending; }
void PointListMembership::retire() { pending = false; }

}
