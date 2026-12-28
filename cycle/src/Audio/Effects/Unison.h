#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <vector>

#include <App/Doc/ParameterValueCodec.h>
#include <Audio/CycleDsp/UnisonCore.h>
#include <Thread/PendingAction.h>

#include "AudioEffect.h"

class Unison :
        public Effect
    ,   private ParameterValueCodec::Values {
public:
    enum { maxUnisonOrder = CycleDsp::maximumUnisonOrder };
    enum Param { Width, PanSpread, Phase, Order, Jitter, Pan, Fine, numParams };

    struct UnivoiceData {
        UnivoiceData() = default;
        UnivoiceData(float pan, float finePct, float phase) :
                pan     (pan)
            ,   finePct (finePct)
            ,   phase   (phase) {
        }

        float pan {};
        float finePct { 0.5f };
        float fine {};
        float phase {};
    };

    // Audio and graphic publication retain the existing, distinct calculation phases.
    struct ParamGroup {
        std::vector<UnivoiceData> voices;
        float panScale { 0.5f };
        float phaseScale { 0.5f };
        float jitterScale { 0.8f };
        float width {};
        int groupModeOrder { 1 };
    };

    struct Snapshot : public ParameterValueCodec::Values {
        int parameterCount() const override { return numParams; }
        double parameterValue(int index) const override;
        juce::var writeJSON() const;
        void writeXML(juce::XmlElement* registry) const;

        std::array<double, numParams> parameters {};
        std::vector<UnivoiceData> voices;
        bool enabled {};
        bool groupMode {};
        std::uint64_t revision {};
    };

    // One registered point in time. Stepwise copying permits cooperative control-side
    // capture; the owner must outlive the cursor. Captures must not be nested.
    // Concurrent captures serialize only with each other, never with commands.
    // Consume finish() once to detach the result and release the capture gate.
    class SnapshotCapture {
    public:
        ~SnapshotCapture();
        SnapshotCapture(const SnapshotCapture&) = delete;
        SnapshotCapture& operator=(const SnapshotCapture&) = delete;
        bool copyNextVoice();
        Snapshot finish() &&;

    private:
        friend class Unison;
        explicit SnapshotCapture(const Unison& unison);

        const Unison& unison;
        std::unique_lock<std::mutex> captureLock;
        Snapshot result;
        size_t count {};
        size_t next {};
    };

    struct WorkCounts {
        std::uint64_t indexedVoiceUpdates {};
        std::uint64_t layoutVoiceVisits {};
        std::uint64_t snapshotRegistrations {};
        std::uint64_t snapshotVoiceCopies {};
        std::uint64_t snapshotVoicePreservations {};
    };

    explicit Unison(SingletonRepo* repo);

    // Bound once by the engine composition root; absent for a standalone domain owner.
    // This preparation callback runs under command locks and must not start saves.
    void bindOrderChanged(std::function<void()> callback, juce::CriticalSection& audioLock);
    bool setEnabled(bool enabled, bool updateOrders = true);
    bool setParameter(int index, double value, int voiceIndex, bool doFurtherUpdate = true);
    void setMode(bool group, int projectedVoice = 0);
    int voiceCount() const;
    std::uint64_t revision() const;
    std::uint64_t restorationGeneration() const;
    WorkCounts workCounts() const;
    // The unindexed values are the legacy codec projection, not an individual view.
    double parameterValue(int index) const override;
    double parameterValue(int index, int voiceIndex) const;
    const ParameterValueCodec::Values& valueView() const { return *this; }
    static double resetValue(int index);

    // These legacy codec slots are projections, not audio-voice selection or DSP commands.
    void projectVoiceParameters(int voiceIndex);
    void reconcileLoadedState();
    SnapshotCapture beginSnapshot() const;
    Snapshot snapshot() const;
    juce::var writeJSON() const;
    bool readJSON(const juce::var& object);
    void writeXML(juce::XmlElement* registry) const;
    bool readXML(const juce::XmlElement* registry);

    void processBuffer(AudioSampleBuffer& buffer) override;
    void audioThreadUpdate() override;

    int getOrder(bool isAudio);
    double getPan(int unisonIndex, bool isAudio = true);
    double getPhase(int unisonIndex, bool isAudio = true);
    double getDetune(int unisonIndex, bool isAudio = true);

    void setVoices(const std::vector<UnivoiceData>& data);
    void resetParameters();
    bool removeVoice(int unisonIdx);
    bool addVoice(const UnivoiceData& data, bool async = true);
    bool isStereo();
    bool isPhased();
    bool isEnabled() const override;
    bool isGroupMode() const;

    const ParamGroup& getGraphicParams() const { return graphicParams; }
    static int calcOrder(double value);

protected:
    bool doParamChange(int index, double value, bool doFurtherUpdate) override;

private:
    enum { RemoveVoice, AddVoice, ChangeOrder, UpdateAll, SetVoices };

    class CommandLock {
    public:
        explicit CommandLock(const Unison& unison);

    private:
        juce::ScopedLock audioLock;
        juce::ScopedLock stateLock;
    };

    int parameterCount() const override { return numParams; }
    bool applyParameter(int index, double value, int voiceIndex, bool doFurtherUpdate);
    void setGroupMode(bool group);
    void modeChanged(int projectedVoice);
    void projectModePhase(int voiceIndex);
    void finishLoad(bool oldGroup, bool group);
    void notifyOrderChanged();
    void updateTunings(bool isAudio, bool force = false);
    void updatePanning(bool isAudio, bool force = false);
    void updatePhases(bool isAudio, bool force = false);
    void updateAll(bool isAudio, bool force = false);
    void increaseVoicesToGroupOrder(bool isAudio);
    void setVoiceData(int voiceIndex, float fine, float pan, float phase);
    bool changeOrderFromValue(bool isAudio, double orderValue);
    bool changeOrderTo(bool isAudio, int newOrder);
    void changeAllOrdersImplicit();
    void trimVoicesToOrder();
    void prepareSnapshotStorage();
    void preserveSnapshotVoice(size_t index);
    void preserveSnapshotRange(size_t first, size_t end);

    struct PreservedVoice {
        UnivoiceData value;
        std::uint64_t generation {};
    };

    struct CaptureState {
        std::vector<PreservedVoice> voices;
        std::uint64_t generation {};
        size_t count {};
        size_t next {};
        bool active {};
    };

    static constexpr std::array<double, numParams> defaultParameters { 0.5, 1.0, 0.5, 0.0, 0.5, 0.5, 0.5 };

    mutable juce::CriticalSection standaloneLock;
    mutable juce::CriticalSection stateMutex;
    mutable std::mutex captureMutex;
    mutable CaptureState captureState;
    juce::CriticalSection* sourceLock {};
    std::function<void()> orderChanged;
    std::atomic<bool> enabled { false };
    bool groupMode { true };
    std::uint64_t stateRevision {};
    std::uint64_t loadGeneration {};
    mutable WorkCounts work;
    std::array<double, numParams> parameterValues = defaultParameters;
    // Mode-generated order projections do not replace the last explicit order command.
    double orderCommand {};

    PendingActionValue<bool> updateAllAction;
    PendingActionValue<int> changeOrderAction;
    PendingActionValue<int> removeVoiceAction;
    PendingActionValue<UnivoiceData> addVoiceAction;
    PendingActionValue<std::vector<UnivoiceData>> setVoicesAction;
    Array<PendingAction*> actions;

    ParamGroup graphicParams;
    ParamGroup audioParams;
};
