#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <App/SingletonAccessor.h>

class OscillatorLayerState : public SingletonAccessor {
public:
    enum class Mode : int { Additive = 0, Subtractive = 1 };
    enum class Edit { Active, Mode, Scratch };
    enum class Parameter { Pan, Range };

    using Target = MeshLibrary::LayerTarget;

    struct Selection {
        Target source;
        int count {};
        bool valid() const { return source.group >= 0; }
    };

    struct Snapshot {
        Target target;
        bool active {};
        int mode {};
        bool modeApplicable {};
        int scratchChannel { -1 };
        bool speedApplicable {};
        double pan {};
        double range {};
        bool rangeApplicable {};
        bool valid() const { return target.group >= 0; }
    };

    struct ParameterChange {
        bool accepted {};
        bool targetChanged {};
    };

    struct ModeCommandResult {
        bool accepted {};
        bool changed {};
        bool publish {};
    };

    struct ScratchTarget {
        std::uint64_t generation {};
        std::uint64_t slot {};
        int channel { -2 };
    };

    struct ScratchChoice {
        ScratchTarget target;
        bool active {};
    };

    struct ScratchResult {
        bool changed {};
        int channel { -2 };
        bool speedApplicable {};
        int sourceGroup { -1 };
        explicit operator bool() const { return changed; }
    };

    struct Availability {
        bool time;
        bool magnitude;
        bool phase;
    };

    struct ScanWork {
        int timeVisits {};
        int magnitudeVisits {};
        int phaseVisits {};
    };

    OscillatorLayerState(SingletonRepo* repo, CriticalSection& audioGate);

    // Values only: callers never retain a library pointer or lock across rendering/preparation.
    Availability availability(ScanWork* work = nullptr) const;
    bool hasTimeLayer() const;
    int activeCount(int group, int* layerVisits = nullptr) const;
    int layerCount(int group) const;
    // O(1), owning facts for the selected durable slot. No topology or sample data.
    Snapshot snapshot(int group) const;
    Selection selection(int group) const;
    Target selectionTarget(const Target& context, int index) const;
    bool selectLayer(const Target& context, const Target& destination);
    // Durable slot access for scalar history: selection is not part of identity.
    // Live controls check current selection/domain separately before continuing.
    std::optional<double> parameterValue(const Target& target, Parameter parameter) const;
    ParameterChange setParameter(const Target& target, Parameter parameter, double value);
    bool isCurrentTarget(const Target& target) const;
    bool shouldRefreshParameterGraphics(const Target& target) const;
    // Menu facts include inactive channels and an explicit unassigned choice.
    // Null has channel -1, current generation and slot zero; -2 is invalid.
    std::vector<ScratchChoice> scratchChoices() const;
    ScratchTarget scratchTarget(int channel) const;

    // Control-thread commands. Publication/voice refresh belongs to the caller, after return.
    bool setActive(int group, int index, bool active);
    bool setMode(int group, int index, int mode);
    // Target commands reject replacement/load/selection changes under the mutation
    // gate. Native mode choices apply only to the magnitude domain; legacy int
    // group/index mode commands retain their existing accepted input contract.
    bool setActive(const Target& target, bool active);
    bool setMode(const Target& target, int mode);
    // C1's spectral mode command also admits Phase. Additive repeats are quiet;
    // Filter repeats retain their original enablement/graphics publication.
    ModeCommandResult commandMode(const Target& target, int mode);
    // After accepting one property, invoke the nonthrowing callback outside both
    // gates, then rebuild/publish routing once. The callback is never retained.
    ScratchResult setScratch(const Target& source, const ScratchTarget& destination,
                             const std::function<void()>& onAccepted = {});

    // C1's source-enable gates; mode edits retain its unconditional spectral refresh.
    bool shouldRefreshGraphics(int group, Edit edit) const;

    // Original load-time cleanup: caller serializes model access; no notification or DSP refresh.
    bool validateTimeScratchChannels();
    bool validateSpectralScratchChannels();

private:
    Snapshot snapshotLocked(int group) const;
    ScratchTarget scratchTargetLocked(int channel) const;
    bool scratchActive(int channel) const;
    bool matchesScratch(const ScratchTarget& target) const;
    bool matchesCurrent(const Target& target) const;
    bool matchesTarget(const Target& target) const;
    static bool parameterApplicable(int group, Parameter parameter);
    static double parameterValue(const MeshLibrary::Properties& props, Parameter parameter);
    bool setActiveLocked(int group, int index, bool active);
    bool setModeLocked(int group, int index, int mode);
    bool acceptsModeTarget(const Target& target, int mode, bool phaseAllowed) const;
    static bool modeApplicable(int group);
    bool clearInvalidScratchChannels(int group, int channelCount);
    bool hasSpectralLayer(int group, bool haveTime, int* layerVisits) const;
    static bool isOscillatorGroup(int group);
    MeshLibrary::Properties* properties(int group, int index) const;

    MeshLibrary& library;
    CriticalSection& audioGate;
};
