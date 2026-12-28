#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/PointListMutation.h>

#include "SessionHistory.h"

class SingletonRepo;
class Vertex;

namespace CycleQt {

// Quiet ordered point-list storage and its stable inverse. Source preparation,
// input completion and inspector publication remain with each editor.
class PointListMembership final : private SessionHistory::Gesture {
    struct Lifetime;

public:
    struct Binding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
    };

    struct Created {
        Vertex* vertex {};
        int index { -1 };
    };

    // Quiet alias retirement only: no observers, source preparation, input
    // completion or audio-owner destruction. Runs outside this service's locks;
    // a caller such as Session replay may already hold the outer audio exclusion.
    using Before = std::function<bool(const Binding&, PointListMutation::Kind, bool forward, bool interactive)>;

    // Quiet, per-invocation admission for the interactive storage write only.
    // It inspects retained capture facts; no observers or mutations. Replay
    // retains durable target policy and never retains this predicate.
    using Admission = std::function<bool()>;

    PointListMembership(SingletonRepo& repo, SessionHistory& history, int group, Before before = {});
    ~PointListMembership() override;
    PointListMembership(const PointListMembership&) = delete;
    PointListMembership& operator=(const PointListMembership&) = delete;

    std::optional<Created> append(const Binding& binding, float phase, float amplitude);
    bool eraseSelected(const Binding& binding);
    bool replaceRange(const Binding& binding, float phaseStart, float phaseEnd,
                      std::vector<std::unique_ptr<Vertex>> replacements, const Admission& admission = {});
    std::optional<Binding> takeReplayedTarget();

private:
    class Action;

    Mesh* resolve(const Binding& binding) const;
    bool current(const Binding& binding) const;
    bool record(const Binding& binding, PointListMutation mutation, const SessionHistory::Operation& operation,
                const Admission& admission = {});
    void clearSelection(const Binding& binding);
    bool changed() const override;
    void retire() override;

    MeshLibrary& library;
    juce::CriticalSection& audio;
    SessionHistory& history;
    const int group;
    Before before;
    std::shared_ptr<Lifetime> lifetime;
    std::optional<Binding> replayed;
    bool pending {};
};

}
