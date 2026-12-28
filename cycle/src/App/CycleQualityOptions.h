#pragma once

#include <array>
#include <functional>

class Settings;
class SingletonRepo;
class SynthAudioSource;

// Original QualityDialog policy. Settings owns preset storage/serialization;
// callers publish only the original dirty result, without creating Undo actions.
class CycleQualityOptions final {
public:
    enum class Control { RealtimeFactor, RenderFactor, ControlOrder, RealtimeResampling, RenderResampling };

    // Preserve the original public QualityDialog item numbers at the C1 boundary.
    enum Item {
        OversampRltm1x = 1, OversampRltm2x, OversampRltm4x, OversampRltm16x,
        OversampRend1x, OversampRend2x, OversampRend4x, OversampRend16x,
        ControlFreq16, ControlFreq64, ControlFreq256, ControlFreq1024, UseCache,
        ResampAlgoRltmLinear, ResampAlgoRltmHermite, ResampAlgoRltmBspline, ResampAlgoRltmSinc,
        ResampAlgoRendLinear, ResampAlgoRendHermite, ResampAlgoRendBspline, ResampAlgoRendSinc,
        HighQualResampling
    };

    struct Choice {
        int item;
        int value;
        const char* label;
        bool visible { true };
    };

    struct Facts {
        int realtimeFactor;
        int renderFactor;
        int controlOrder;
        int realtimeResampling;
        int renderResampling;
        int smoothing;
        int realtimeSubsample;
        int renderSubsample;

        bool operator==(const Facts& other) const;
        bool operator!=(const Facts& other) const { return !(*this == other); }
    };

    struct Result {
        bool accepted {};
        bool changed {};
        bool markModified {};
    };

    inline static constexpr std::array<Control, 5> controls {
        Control::RealtimeFactor, Control::RenderFactor, Control::ControlOrder,
        Control::RealtimeResampling, Control::RenderResampling
    };

    explicit CycleQualityOptions(SingletonRepo& repo);

    static const std::array<Choice, 4>& choices(Control control);
    Facts facts() const;
    int selectedItem(Control control) const;
    // C1 supplies its asynchronous EditWatcher publisher to preserve original
    // dirty/latency ordering. Native callers publish Result after owned mutation.
    Result choose(int item, const std::function<void()>& publishModified = {});
    Result toggleSmoothing();

private:
    void updateLatency();

    SingletonRepo& repo;
    Settings& settings;
    SynthAudioSource& source;
};
