#pragma once

class Settings;
class SingletonRepo;
enum class ScalarSurfaceTimeStyle;

// Original waveform presentation options. Settings owns global display and
// preset colour values; callers retain their dirty and repaint delivery.
class WaveformViewState final {
public:
    struct Selection {
        bool accepted {};
        bool changed {};
    };

    explicit WaveformViewState(SingletonRepo& repo);

    bool waterfallEnabled() const;
    bool setWaterfall(bool enabled);

    int savedTimeSurfaceStyle() const;
    // Validated saved value; synchronization with a renderer remains host-owned.
    ScalarSurfaceTimeStyle timeSurfaceStyle() const;
    // True means a valid choice was accepted, including the current style.
    bool selectTimeSurfaceStyle(int savedIndex);

    int processingStage() const;
    int rawDrawWave() const;
    // Validates stored stage values only; menu availability remains presentation-owned.
    Selection selectProcessingStage(int stage);

    int detailReductionFactor() const;
    Selection selectDetailReduction(int factor);

private:
    Settings& settings;
};
