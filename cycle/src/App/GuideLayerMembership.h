#pragma once

#include <functional>

#include <App/MeshLibrary.h>

class GuideCurveGraphicSource;
class GuideCurveRuntime;
class SingletonRepo;
class SynthAudioSource;

// Original Guide add/remove preparation, with owning facts before publication.
class GuideLayerMembership final {
public:
    using Target = MeshLibrary::LayerTarget;
    enum class Kind { None, Append, Erase, ResetLast };

    struct Result {
        Kind kind { Kind::None };
        Target previous;
        Target current;
        bool selectedBindingChanged {};
        bool globalRefresh {};
        explicit operator bool() const { return kind != Kind::None; }
    };

    // Synchronous and nonthrowing. Retire input while its targets still exist;
    // return false if the caller retired. Admission is checked again afterward.
    using Accepted = std::function<bool(Kind, const Target&)>;
    // Publishes owning completed facts or balances a toolkit gate after domain
    // preparation, before raw callbacks can start a successor command.
    using Prepared = std::function<void(const Result&)>;

    GuideLayerMembership(SingletonRepo& repo, GuideCurveGraphicSource& graphic);
    bool canMutate(const Target& context) const;
    Result add(const Target& context, const Accepted& onAccepted = {}, const Prepared& onPrepared = {});
    Result remove(const Target& context, const Accepted& onAccepted = {}, const Prepared& onPrepared = {});

private:
    Result change(Target context, bool adding, const Accepted& onAccepted, const Prepared& onPrepared);
    Result prepare(const Target& context, Kind kind, const MeshLibrary::LayerMutation& mutation);

    MeshLibrary& library;
    GuideCurveRuntime& guides;
    SynthAudioSource& source;
    GuideCurveGraphicSource& graphic;
};
