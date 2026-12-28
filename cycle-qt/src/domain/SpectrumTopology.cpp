#include <utility>

#include "SpectrumTopology.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

}

SpectrumTopology::SpectrumTopology(SingletonRepo& repo, SessionHistory& history, PreparedMeshSelection& cache,
        MeshPointMembership::Before before, MeshPointMembership::BeforeDetaching beforeDetaching) :
        cache      (cache)
    ,   membership (repo, history, std::move(before), {}, [this](const Binding& binding) {
        if (ownsCache(binding)) {
            this->cache.indexStorage();
        }
    }, std::move(beforeDetaching)) {
}

bool SpectrumTopology::ownsCache(const Binding& binding) const {
    return binding.mesh == cache.mesh() && sameTarget(binding.target, cache.target());
}

void SpectrumTopology::retainCompletion(const Binding& binding, bool relocate) {
    if (ownsCache(binding)) {
        pending = Pending { { binding, relocate }, cache.snapshot() };
    }
}

std::optional<MeshPointMembership::Created> SpectrumTopology::create(
        const Binding& binding, const MeshPointMembership::Context& context) {
    auto created = membership.create(binding, context);
    if (created) {
        retainCompletion(binding, true);
    }
    return created;
}

bool SpectrumTopology::eraseSelected(const Binding& binding, std::shared_ptr<CollisionDetector> collision) {
    if (!membership.eraseSelected(binding, std::move(collision))) {
        return false;
    }
    retainCompletion(binding, true);
    return true;
}

bool SpectrumTopology::replacePencilRange(const Binding& binding, std::vector<Intercept> fitted,
        Rasterization::SnapshotView prepared, const MorphPosition& interactionMorph,
        std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent) {
    if (!membership.replaceRange(binding,
            { Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue),
              std::move(prepared), std::move(fitted), interactionMorph },
            std::move(collision), stillCurrent) || !stillCurrent()) {
        return false;
    }
    retainCompletion(binding, true);
    return true;
}

std::optional<MeshPointMembership::Replay> SpectrumTopology::takeReplayedTarget() {
    auto replayed = membership.takeReplayedTarget();
    if (replayed) {
        retainCompletion(replayed->binding, replayed->forward);
    }
    return replayed;
}

std::optional<SpectrumTopology::Completion> SpectrumTopology::takePreparedCompletion(
        const Binding& binding, const Rasterization::SnapshotView& prepared) {
    if (!pending || pending->completion.binding.mesh != binding.mesh
            || !sameTarget(pending->completion.binding.target, binding.target)
            || &pending->previous.intercepts() == &prepared.intercepts()) {
        return std::nullopt;
    }
    auto completed = pending->completion;
    pending.reset();
    return completed;
}

void SpectrumTopology::retire() { pending.reset(); }

}
