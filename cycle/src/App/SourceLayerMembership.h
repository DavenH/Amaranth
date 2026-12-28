#pragma once

#include <functional>

#include <App/MeshLibrary.h>

class OscillatorLayerState;
class SingletonRepo;
class SynthAudioSource;

// Original source add/remove lifecycle. Storage retains factory/erase semantics;
// the source owns audio exclusion and Time's existing voice preparation boundary.
class SourceLayerMembership final {
public:
    using Target = MeshLibrary::LayerTarget;
    enum class Kind { None, Append, Erase, ResetLast };

    struct Result {
        Kind kind { Kind::None };
        Target previous;
        Target current;
        bool selectedBindingChanged {};
        explicit operator bool() const { return kind != Kind::None; }
    };

    // Synchronous, nonthrowing acceptance hook before mutation/publication, after
    // live target admission. It may retire the original gesture and mark dirty.
    using Accepted = std::function<void(Kind, const Target&)>;

    explicit SourceLayerMembership(SingletonRepo& repo);
    bool canMutate(const Target& context) const;
    Result add(const Target& context, const Accepted& onAccepted = {});
    Result remove(const Target& context, const Accepted& onAccepted = {});

private:
    Result change(const Target& context, bool adding, const Accepted& onAccepted);

    MeshLibrary& library;
    OscillatorLayerState& layers;
    SynthAudioSource& source;
};
