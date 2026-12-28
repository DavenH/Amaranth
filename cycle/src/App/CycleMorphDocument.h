#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>

#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>
#include <Inter/MorphPositioner.h>

class Document;
class Settings;
class ModulationService;

// Authored morph state only. Graphic distortion, selection and update scheduling belong to hosts.
class CycleMorphDocument final :
        public SingletonAccessor
    ,   public Savable
    ,   public MorphPositioner {
public:
    enum : unsigned { Time = 1, Red = 2, Blue = 4, Pan = 8, Depths = 16, Policy = 32, All = 63 };

    struct Snapshot {
        std::array<double, 4> values {};
        std::array<float, 3> viewDepth { 1.f, 1.f, 1.f };
        std::array<float, 3> insertDepth { 1.f, 1.f, 1.f };
        int primaryAxis {};
        std::array<int, 3> linking {};
        std::array<int, 3> rangeEnabled {};
        // Publication ordering only, not persisted model content or a concurrency token.
        std::uint64_t generation {};

        // Compact order: Time, Red, Blue, Pan; public dimension APIs use Vertex identifiers.
        double value(int dimension) const;
        bool primaryPositionChangedFrom(const Snapshot& previous) const;
        MorphPosition position() const;
        MorphPosition offset(bool withDepths) const;
        int midiKey() const;
        juce::var writeJSON() const;
        void writeXML(juce::XmlElement* element) const;
    };

    struct Change {
        Snapshot snapshot;
        unsigned touched;
        bool fromRestore {};
        // Bound value acceptance is separate from a live morph intent.
        bool quietControl {};
    };

    class Subscription;

    // A detached notification, safe to deliver after its input origin or document has gone away.
    class Publication final {
    public:
        void deliver() const;

    private:
        friend class CycleMorphDocument;
        Publication(CycleMorphDocument& owner, Subscription* origin, Change change);
        juce::WeakReference<CycleMorphDocument> owner;
        juce::WeakReference<Subscription> origin;
        Change change;
    };

    class PublicationScheduler {
    public:
        virtual ~PublicationScheduler() = default;
        // Transport only: enqueue exactly once, never deliver inside a framework value assignment.
        virtual void post(Publication publication) = 0;
    };

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void morphChanged(const Change& change) = 0;
    };

    class Subscription final {
    public:
        ~Subscription();
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;

    private:
        friend class CycleMorphDocument;
        Subscription(CycleMorphDocument& owner, Listener& listener, PublicationScheduler* scheduler);
        juce::WeakReference<CycleMorphDocument> owner;
        Listener* listener;
        PublicationScheduler* scheduler;

        JUCE_DECLARE_WEAK_REFERENCEABLE(Subscription)
    };

    CycleMorphDocument(SingletonRepo* repo, Document& document, Settings& settings, ModulationService& modulation);
    ~CycleMorphDocument() override;
    void init() override;
    void applyStartupDefaults();
    void detach();

    // Control commands and subscriptions share a serialized lifecycle. Callbacks run outside the gate.
    bool setValue(int dimension, double value, Subscription* origin = nullptr);
    bool setPan(double value, Subscription* origin = nullptr);
    // Shared ValueSource acceptance; no live modulation or graphic preparation.
    // A scheduled origin retains publication outside the framework assignment.
    bool acceptControlValue(int dimension, double value, Subscription* origin = nullptr);
    // Announce the latest accepted control state without accepting or advancing it.
    // The owning receipt remains valid if a notification retires the caller.
    std::optional<Snapshot> completeControlValue(int dimension, Subscription* origin = nullptr);
    void setDepth(int dimension, float depth, Subscription* origin = nullptr);
    void setViewDepth(int dimension, float depth, Subscription* origin = nullptr);
    void setKeyValueForNote(int note);
    bool setPrimaryDimension(int dimension, Subscription* origin = nullptr);
    void setLinked(int dimension, bool linked, Subscription* origin = nullptr);
    void toggleLinked(int dimension, Subscription* origin = nullptr);
    void setRangeEnabled(int dimension, bool enabled, Subscription* origin = nullptr);
    void toggleRangeEnabled(int dimension, Subscription* origin = nullptr);

    // Quiet acceptance and live delivery are separate so legacy GUI scheduling retains its order.
    // Equal live Blue values are deliberately delivered again; restore never calls this operation.
    void deliverLivePosition(int dimension, float value);
    void updateModPosition(int dimension, float value);

    // Pan has no Vertex coordinate. Other dimensions use the original Vertex identifiers.
    static constexpr int panDimension = -1;
    static bool requiresGraphicGridRefresh(int dimension, int primaryAxis, int viewStage);

    Snapshot snapshot() const;
    std::unique_ptr<Subscription> subscribe(Listener& listener, PublicationScheduler* scheduler = nullptr);
    double commandValue(int dimension) const;
    double pan() const;
    int getCurrentMidiKey() const;
    float getPrimaryViewDepth() const;

    MorphPosition getMorphPosition() override;
    MorphPosition getOffsetPosition(bool withDepths) override;
    int getPrimaryDimension() override;
    bool usesLineDepthFor(int dimension) override;
    float getDepth(int dimension) override;
    float getValue(int dimension) override;
    float getYellow() override;
    float getRed() override;
    float getBlue() override;

    void writeXML(juce::XmlElement* element) const override;
    bool readXML(const juce::XmlElement* element) override;
    juce::var writeJSON() const override;
    bool readJSON(const juce::var& object) override;

private:
    bool accept(int index, double value, Subscription* origin, bool quietControl = false);
    void restore(const Snapshot& restored);
    void publish(unsigned touched, Subscription* origin = nullptr, bool fromRestore = false,
                 bool quietControl = false);
    void dispatch(const Change& change, Subscription* origin);
    void notify(const Change& change, Subscription* origin);
    Snapshot snapshotLocked() const;
    void publishCoordinates();

    bool startupApplied {};
    unsigned accepted {};
    std::uint64_t publicationGeneration {};
    struct Authored {
        std::array<double, 4> values {};
        std::array<float, 3> viewDepth { 1.f, 1.f, 1.f };
        std::array<float, 3> insertDepth { 1.f, 1.f, 1.f };
    } authored;
    Document* document;
    Settings& settings;
    ModulationService& modulation;
    mutable juce::CriticalSection gate;
    std::array<std::atomic<float>, 3> coordinates {};
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_WEAK_REFERENCEABLE(CycleMorphDocument)
};
