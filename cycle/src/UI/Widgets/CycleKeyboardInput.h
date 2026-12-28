#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <vector>

#include "JuceHeader.h"

// Horizontal Cycle input extracted from JUCE 8.0.4-dirty, source commit
// 51d11a2be6d5c97ccf12b4e5e827006e19f0555a. See CycleKeyboardInput.cpp
// for the original copyright/licence notice and extraction boundaries.
class CycleKeyboardInput {
public:
    enum class Phase { Enter, Move, Down, Drag, Up, Leave };

    struct Pointer {
        juce::Point<float> position;
        int sourceIndex {};
        bool rightButton {};
    };

    struct Hit {
        int note { -1 };
        float velocity {};
    };

    struct Frame {
        int width {};
        int height {};
        std::array<juce::Rectangle<float>, 128> keys;
        juce::Rectangle<int> scrollDown;
        juce::Rectangle<int> scrollUp;
        bool canScrollDown {};
        bool canScrollUp {};
    };

    struct Change {
        std::bitset<128> repaintNotes;
        bool frameChanged {};
        std::optional<int> feedbackNote;
        std::optional<int> sampleRetuneNote;
    };

    struct WorkCounts {
        uint64_t hitTests {};
        uint64_t keyVisits {};
        uint64_t midiCommands {};
        uint64_t geometryBuilds {};
    };

    explicit CycleKeyboardInput(juce::MidiKeyboardState&);
    ~CycleKeyboardInput();

    Change resize(int width, int height);
    Change setLowestVisibleKey(float note);
    Change scrollOctave(int direction);
    Change wheel(float deltaX, float deltaY);
    Change pointer(Phase, Pointer);
    Change cancelPointers();
    Change setAuditionKey(int);

    int auditionKey() const { return highlightedNote; }
    int hoveredNote(int sourceIndex = 0) const;
    bool hovered(int note) const;
    float lowestVisibleKey() const { return firstKey; }
    Hit hitTest(juce::Point<float>) const;
    const Frame& frame() const { return currentFrame; }
    WorkCounts workCounts() const { return work; }

private:
    struct Source {
        int index {};
        int over { -1 };
        int down { -1 };
        bool captured {};
        std::optional<juce::Point<float>> deferredLeave;
    };

    Source& source(int index);
    bool held(int note) const;
    static void repaintNote(Change&, int note);
    void midi(Change&, bool on, int note, float velocity);
    void updateNote(Change&, juce::Point<float>, bool down, int sourceIndex);
    void leave(Change&, juce::Point<float>, int sourceIndex);
    void press(Change&, Phase, Pointer);
    void release(Change&, Pointer);
    void rebuildFrame();
    Hit findNote(juce::Point<float>, bool unscrolled) const;
    int findKey(float x, const int* pitchClasses, int count, bool unscrolled) const;

    bool useMousePositionForVelocity { true };
    int highlightedNote { 60 };
    float firstKey { 48.0f };
    float velocity { 1.0f };
    float keyOffset {};

    Frame currentFrame;
    mutable WorkCounts work;
    std::array<juce::Range<float>, 128> fixedPositions;
    std::array<juce::Range<float>, 128> visiblePositions;
    std::vector<Source> sources { Source {} };
    juce::MidiKeyboardState& state;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CycleKeyboardInput)
};
