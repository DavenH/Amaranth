#pragma once

#include <array>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <App/EditWatcher.h>
#include <Inter/InteractorListener.h>

#include "CycleTestHarness.h"
#include "EnvelopeConstructionObservations.h"

class EnvelopeInter2D;
class MorphPanel;
class SingletonRepo;

namespace EnvelopeConstructionProof {

    struct RasterHook : Updateable::Listener {
        void preUpdateHook(int type) override;
        void postUpdateHook(int type) override;

        int group {};
        std::function<void(int, int, bool)> observe;
    };

    class Fixture :
            private MeshLibrary::Listener
        ,   private InteractorListener
        ,   private EditWatcher::Client {
    public:
        Fixture();
        ~Fixture() override;

        SingletonRepo& repo() const;
        MeshLibrary& library() const;
        EnvelopeInter2D& interactor() const;
        MorphPanel& morph() const;
        EditWatcher& watcher() const;
        EnvRasterizer& rasterizer(int group) const;
        int& setting(int key) const;

        void selectGroup(int group);
        void ranges(
                const std::array<float, 3>& position,
                const std::array<float, 3>& depth,
                bool enabled);
        void seedSelection();
        void addUnrelatedLayers(int count);
        Mesh& standalone(const juce::String& name, bool envelope);
        juce::var layout() const;
        juce::var record(const juce::String& name, Mesh* target, const std::function<void()>& action);

    private:
        juce::var state(Mesh* target);
        juce::var interactionState() const;
        juce::var insertionState() const;
        juce::var rasterizerBinding() const;
        void observeRasterizer(int group, int type, bool before);
        void event(const char* name, int group = -1, int index = -1);

        void layerAdded(int group, int index) override;
        void layerChanged(int group, int index) override;
        void effectiveMeshChanged(int group, Mesh* mesh) override;
        void selectionChanged(Mesh* mesh, const std::vector<VertexFrame>& frames) override;
        void cubesAdded(const std::vector<VertCube*>& cubes) override;
        void cubesRemoved(const std::vector<VertCube*>& cubes) override;
        void updateTitle(const juce::String& title) override;
        void notifyChange() override;

        // Updateable has no listener removal API. These hooks outlive the harness,
        // and their callbacks are disarmed before any collaborator is destroyed.
        std::array<RasterHook, 3> hooks;
        std::unique_ptr<CycleTestSupport::CycleTestHarness> harness;
        std::unique_ptr<CycleTestSupport::ScopedPresetLoadSuppression> suppression;
        std::unique_ptr<MeshLibrary::ListenerSubscription> subscription;
        std::vector<std::unique_ptr<Mesh, MeshDestroyer>> standaloneMeshes;
        Identities identities;
        juce::Array<juce::var> events;
        Mesh* observedTarget {};
        bool recording {};
    };

    juce::var capture();
}
