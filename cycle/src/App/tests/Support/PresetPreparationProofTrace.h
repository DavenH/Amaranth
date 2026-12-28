#pragma once

#include <memory>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "../../CycleEffectsDocument.h"
#include "../../CycleMeshDocument.h"

namespace PresetPreparationProof {
    // A debugger breakpoint observes this marker; it neither prepares nor changes the engine.
    void phaseMarker(const char* phase);

    struct Work {
        MeshOperationDiagnostics::Counts meshes;
        juce::uint64 reads {};
        juce::uint64 guideFills {};
        juce::uint64 guideBakes {};
    };

    Work measure(SingletonRepo& repo);
    juce::var difference(const Work& before, const Work& after);
    juce::var captureState(SingletonRepo& repo, bool initialControllerDefined);

    // Every file is new and flushed immediately so a crash retains its last completed boundary.
    class Journal final : public juce::Logger {
    public:
        explicit Journal(const juce::File& directory);
        ~Journal() override;

        void setScope(const juce::String& nextScope);
        void mark(const juce::String& phase);
        void event(const juce::String& name, const juce::var& data = {});
        void snapshot(const juce::String& name, const juce::var& value);
        void finish(double sampleRate, bool includeAudio, int initialHostDispatchMs = 80);
        void logMessage(const juce::String& message) override;

    private:
        juce::File directory;
        std::unique_ptr<juce::FileOutputStream> events;
        std::unique_ptr<juce::FileOutputStream> runtimeLog;
        juce::Logger* previousLogger;
        juce::CriticalSection logLock;
        juce::String scope { "boot" };
        juce::Array<juce::var> snapshots;
        int assertionLines {};
    };

    // Catch bypasses JUCE's standalone Xlib initialization. Keep this alive beyond GUI teardown.
    class XlibThreading final {
    public:
        explicit XlibThreading(Journal& journal);

    private:
        juce::DynamicLibrary library;
    };

    // Public, read-only observers supplement the debugger's internal phase/activation trace.
    class Observers final :
            public Document::Listener
        ,   public MeshLibrary::Listener
        ,   public CycleEffectsDocument::Listener
        ,   public CycleMeshDocument::Listener {
    public:
        Observers(SingletonRepo& repo, Journal& journal);
        ~Observers() override;

        void documentAboutToLoad() override;
        void documentHasLoaded() override;
        void layerGroupAdded(int group) override;
        void layerChanged(int group, int index) override;
        void effectiveMeshChanged(int group, Mesh* mesh) override;
        void effectRestored(const Effect* effect, CycleEffectsDocument::Format format, bool accepted) override;
        void envelopesRestored() override;

        int loadsStarted() const { return started; }
        int loadsCompleted() const { return completed; }

    private:
        SingletonRepo& repo;
        Journal& journal;
        Document& document;
        std::unique_ptr<MeshLibrary::ListenerSubscription> meshes;
        std::unique_ptr<CycleEffectsDocument::Subscription> effects;
        std::unique_ptr<CycleMeshDocument::Subscription> envelopes;
        int started {};
        int completed {};
    };
}
