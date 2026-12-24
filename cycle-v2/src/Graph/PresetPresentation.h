#pragma once

#include <JuceHeader.h>

#include <cstddef>
#include <optional>
#include <map>
#include <vector>

namespace CycleV2 {

enum class PresetPreviewView {
    Time,
    Spectrum,
    Waveform
};

struct PresetPreviewImage {
    juce::MemoryBlock jpegData;
    int width {};
    int height {};
    PresetPreviewView view { PresetPreviewView::Spectrum };

    bool isValid() const;
};

struct PresetMidiNote {
    int pitch { 60 };
    int velocity { 100 };
    double startSeconds {};
    double durationSeconds { 0.5 };
};

struct PresetMidiControl {
    int controller { 1 };
    int value {};
    double timeSeconds {};
};

struct PresetMidiSequence {
    static constexpr size_t maximumPlaybackEvents = 2048;
    static constexpr size_t maximumControls = 512;
    static constexpr double maximumDurationSeconds = 120.0;
    static constexpr double defaultTempoBpm = 120.0;
    static constexpr double minimumTempoBpm = 20.0;
    static constexpr double maximumTempoBpm = 300.0;

    double durationSeconds { 4.0 };
    std::vector<PresetMidiNote> notes;
    std::vector<PresetMidiControl> controls;

    double tempoBpm { defaultTempoBpm };

    static constexpr bool isValidTempo(double bpm) {
        return bpm >= minimumTempoBpm && bpm <= maximumTempoBpm;
    }

    static constexpr bool fitsEventBudget(size_t noteCount, size_t controlCount) {
        return controlCount <= maximumControls
                && noteCount <= (maximumPlaybackEvents - controlCount) / 2;
    }

    bool canAddNote() const { return fitsEventBudget(notes.size() + 1, controls.size()); }
    bool canAddControl() const { return fitsEventBudget(notes.size(), controls.size() + 1); }
    bool empty() const { return notes.empty() && controls.empty(); }
};

struct PresetPresentation {
    juce::String title;
    juce::String author;
    juce::String pack;
    juce::String description;
    juce::String timeSurfaceStyle;
    juce::String waveformColourStyle;
    juce::String bipolarSpectralSurfaceStyle;
    juce::StringArray tags;
    bool tagsSpecified {};
    int rating {};
    std::optional<PresetPreviewImage> preview;
    juce::String patternId;
    std::optional<PresetMidiSequence> sequence;
    std::optional<juce::Point<float>> outputSpyPosition;
    bool outputSpyVisible { true };
    PresetPreviewView outputSpyView { PresetPreviewView::Spectrum };
    std::vector<juce::String> comparisonSpyPins;
    std::map<juce::String, double> spyNoteOffTimes;

    bool empty() const;
};

struct PresetPresentationDecodeResult {
    PresetPresentation presentation;
    juce::String warning;
};

class PresetPresentationCodec {
public:
    static juce::var writeJSON(const PresetPresentation& presentation);
    static PresetPresentationDecodeResult readJSON(const juce::var& value);
    static PresetPresentationDecodeResult readMetadataJSON(const juce::var& value);
    static juce::var writeSequenceJSON(const PresetMidiSequence& sequence);
    static std::optional<PresetMidiSequence> readSequenceJSON(const juce::var& value);
};

juce::String idForPresetPreviewView(PresetPreviewView view);
std::optional<PresetPreviewView> presetPreviewViewForId(const juce::String& id);

}
