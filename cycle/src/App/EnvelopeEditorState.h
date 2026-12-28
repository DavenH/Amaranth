#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include <App/MeshLibrary.h>

class Mesh;
class MeshLibrary;
class SingletonRepo;

// Shared control-side commands extracted from EnvelopeInter2D. The caller owns
// source locking, toolkit selection reset and publication after the command.
class EnvelopeEditorState {
public:
    enum class Configuration : int {
        Dynamic = 1, SyncTempo, Global, Logarithmic,
        Scale1_16x, Scale1_4x, Scale1_2x, Scale1x, Scale2x, Scale4x, Scale16x
    };

    enum Change : unsigned {
        Selection = 1, Properties = 2, Duration = 4, Grid = 8, Structure = 16, Enablement = 32
    };

    struct Result {
        unsigned changes {};
        bool persisted {};
        bool globalRefresh {};
        explicit operator bool() const { return changes != 0; }
    };

    using Target = MeshLibrary::LayerTarget;
    using BeforeLayerRemoval = std::function<bool(const Target&, const Mesh&)>;

    struct MenuItem {
        int id {};
        const char* title {};
        bool checked {};
        std::vector<MenuItem> children;
    };

    // Hooks are quiet/nonthrowing: retire borrowed identities without calling observers
    // or mutating storage. Removal receives the still-owned actual durable mesh.
    // Admission and destructive command ordering remain in this shared owner.
    explicit EnvelopeEditorState(SingletonRepo& repo, std::function<void()> beforeBindingChange = {},
                                 BeforeLayerRemoval beforeLayerRemoval = {});

    static const std::array<int, 4>& groupOrder();
    int currentGroup() const;
    int groupIndex() const;
    int currentLayer() const;
    int layerCount() const;
    bool hasGroup(int group) const;
    bool groupAvailable(int group) const;
    bool anyActive(int group, int* layerVisits = nullptr) const;
    bool enabled() const;
    bool enableAvailable() const;
    bool configurable() const;
    bool configurationActive() const;
    bool tempoSynced() const;
    bool canMutateLayers() const;
    bool scratchAffectsCurrent(int group) const;
    Target target() const;
    Target selectionTarget(const Target& context, int index) const;
    std::vector<MenuItem> configurationItems() const;
    std::vector<MenuItem> configurationItems(int group) const;

    Result selectGroup(int group, bool force = false);
    Result stepGroup(int delta);
    Result selectLayer(int index);
    Result selectLayer(const Target& context, const Target& destination);
    Result addLayer();
    Result removeLayer();
    Result toggleEnabled();
    Result chooseConfiguration(const Target& target, int id);

private:
    bool matches(const Target& target) const;
    Result finishMembershipChange(bool removing);
    MeshLibrary& library() const;

    SingletonRepo& repo;
    std::function<void()> beforeBindingChange;
    BeforeLayerRemoval beforeLayerRemoval;
};
