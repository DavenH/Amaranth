#include <array>
#include <type_traits>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <App/SingletonRepo.h>

#include "Support/CycleTestHarness.h"
#include "../../UI/Widgets/CycleKeyboardInput.h"
#include "../../UI/Widgets/MidiKeyboard.h"

namespace {

using Input = CycleKeyboardInput;
using Phase = Input::Phase;

static_assert(!std::is_base_of_v<juce::Component, Input>);
static_assert(std::is_same_v<MidiKeyboard::Orientation, juce::KeyboardComponentBase::Orientation>);
static_assert(!std::is_base_of_v<juce::MidiKeyboardComponent, MidiKeyboard>);

struct MidiEvent {
    bool on;
    int channel;
    int note;
    float velocity;
};

class MidiRecorder : public juce::MidiKeyboardState::Listener {
public:
    explicit MidiRecorder(juce::MidiKeyboardState& stateToUse) : state(stateToUse) {
        state.addListener(this);
    }

    ~MidiRecorder() override {
        state.removeListener(this);
    }

    void handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float velocity) override {
        events.push_back({ true, channel, note, velocity });
    }

    void handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float velocity) override {
        events.push_back({ false, channel, note, velocity });
    }

    std::vector<MidiEvent> events;

private:
    juce::MidiKeyboardState& state;
};

void requireEvents(const std::vector<MidiEvent>& actual, const std::vector<MidiEvent>& expected) {
    REQUIRE(actual.size() == expected.size());
    for (size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        REQUIRE(actual[index].on == expected[index].on);
        REQUIRE(actual[index].channel == expected[index].channel);
        REQUIRE(actual[index].note == expected[index].note);
        REQUIRE(actual[index].velocity == Catch::Approx(expected[index].velocity).margin(0.0000001));
    }
}

juce::MouseEvent mouseEvent(juce::Component& component, juce::Point<float> position, int buttons = 0) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position, juce::ModifierKeys(buttons),
             1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &component, &component, juce::Time(1), position,
             juce::Time(1), 1, buttons != 0 };
}

void clickArrow(MidiKeyboard& keyboard, int index) {
    auto* arrow = keyboard.getChildComponent(index);
    REQUIRE(arrow != nullptr);
    arrow->mouseEnter(mouseEvent(*arrow, { 6.0f, 40.0f }));
    arrow->mouseDown(mouseEvent(*arrow, { 6.0f, 40.0f }, juce::ModifierKeys::leftButtonModifier));
    arrow->mouseUp(mouseEvent(*arrow, { 6.0f, 40.0f }));
}

struct OriginalDriver {
    MidiKeyboard& keyboard;

    void resize(int width, int height) { keyboard.setSize(width, height); }
    void lowest(int note) { keyboard.setLowestVisibleKey(note); }
    void audition(int note) { keyboard.setAuditionKey(note); }
    [[nodiscard]] int lowest() const { return keyboard.getLowestVisibleKey(); }
    [[nodiscard]] int audition() const { return keyboard.getAuditionKey(); }
    [[nodiscard]] Input::Hit hit(juce::Point<float> point) const { return keyboard.getNoteAndVelocityAtPosition(point); }
    [[nodiscard]] juce::Rectangle<float> area(int note) const { return keyboard.getRectangleForKey(note); }
    void scroll(int direction) { clickArrow(keyboard, direction > 0 ? 1 : 0); }
    [[nodiscard]] bool arrowVisible(int index) const { return keyboard.getChildComponent(index)->isVisible(); }
    [[nodiscard]] juce::Rectangle<int> arrowBounds(int index) const { return keyboard.getChildComponent(index)->getBounds(); }

    void wheel(float deltaX, float deltaY) {
        juce::MouseWheelDetails details {};
        details.deltaX = deltaX;
        details.deltaY = deltaY;
        keyboard.mouseWheelMove(mouseEvent(keyboard, { 100.0f, 40.0f }), details);
    }

    void pointer(Phase phase, Input::Pointer pointer) {
        using Handler = void (juce::Component::*)(const juce::MouseEvent&);
        const std::array<Handler, 6> handlers {
            &juce::Component::mouseEnter, &juce::Component::mouseMove, &juce::Component::mouseDown,
            &juce::Component::mouseDrag, &juce::Component::mouseUp, &juce::Component::mouseExit
        };
        const int buttons = phase == Phase::Down || phase == Phase::Drag
            ? (pointer.rightButton ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier) : 0;
        (keyboard.*handlers[size_t(phase)])(mouseEvent(keyboard, pointer.position, buttons));
    }
};

struct CoreDriver {
    Input& input;

    void resize(int width, int height) { input.resize(width, height); }
    void lowest(int note) { input.setLowestVisibleKey(float(note)); }
    void audition(int note) { input.setAuditionKey(note); }
    [[nodiscard]] int lowest() const { return int(input.lowestVisibleKey()); }
    [[nodiscard]] int audition() const { return input.auditionKey(); }
    [[nodiscard]] Input::Hit hit(juce::Point<float> point) const { return input.hitTest(point); }
    [[nodiscard]] juce::Rectangle<float> area(int note) const { return input.frame().keys[note]; }
    void scroll(int direction) { input.scrollOctave(direction); }
    void wheel(float deltaX, float deltaY) { input.wheel(deltaX, deltaY); }
    [[nodiscard]] bool arrowVisible(int index) const { return index == 0 ? input.frame().canScrollDown : input.frame().canScrollUp; }
    [[nodiscard]] juce::Rectangle<int> arrowBounds(int index) const { return index == 0 ? input.frame().scrollDown : input.frame().scrollUp; }

    void pointer(Phase phase, Input::Pointer pointer) {
        const auto before = input.workCounts();
        input.pointer(phase, pointer);
        const auto after = input.workCounts();
        REQUIRE(after.geometryBuilds == before.geometryBuilds);
        REQUIRE(after.hitTests - before.hitTests <= 2);
        REQUIRE(after.keyVisits - before.keyVisits <= 256);
    }
};

// Frozen BEFORE replacing MidiKeyboard, using CycleTestHarness, suppression and
// actual original virtual handlers/listener (DISPLAY unset, headless JUCE peer).
// build/qt-frontend-keyboard-20261027/original-input.json, SHA-256:
// d22c80561fa6f6aa8fc871ce604bc341a5533ca49b6b50a6858ae759385b6eb8.
// The one-shot exporter was removed: neither caller can regenerate this oracle.
struct PointerSample {
    const char* id;
    Phase phase;
    juce::Point<float> position;
    bool right;
    int audition;
    int down;
    std::vector<MidiEvent> events;
};

const PointerSample pointerSamples[] {
    { "enter-white", Phase::Enter, { 89.6f, 40.4f }, false, 60, -1, {} },
    { "hover-next", Phase::Move, { 102.4f, 40.4f }, false, 60, -1, {} },
    { "white-down", Phase::Down, { 89.6f, 40.4f }, false, 60, 48, { { true, 1, 48, 0.25f } } },
    { "same-key-vertical", Phase::Drag, { 89.6f, 60.6f }, false, 60, 48, {} },
    { "gliss-black", Phase::Drag, { 96.2f, 20.6f }, false, 60, 49,
      { { false, 1, 48, 0.09843749553f }, { true, 1, 49, 0.09843749553f } } },
    { "gliss-white", Phase::Drag, { 102.4f, 40.4f }, false, 60, 50,
      { { false, 1, 49, 0.25f }, { true, 1, 50, 0.25f } } },
    { "drag-outside", Phase::Drag, { 350.0f, 120.0f }, false, 60, 50, {} },
    { "up-outside", Phase::Up, { 350.0f, 120.0f }, false, 60, -1, { { false, 1, 50, 0.0f } } },
    { "leave", Phase::Leave, { 350.0f, 120.0f }, false, 60, -1, {} },
    { "right-enter", Phase::Enter, { 89.6f, 40.4f }, false, 60, -1, {} },
    { "right-down", Phase::Down, { 96.2f, 20.6f }, true, 49, -1, {} },
    { "right-drag", Phase::Drag, { 102.4f, 40.4f }, true, 49, 50, { { true, 1, 50, 0.25f } } },
    { "right-gliss", Phase::Drag, { 114.2f, 60.6f }, true, 49, 52,
      { { false, 1, 50, 0.5814062357f }, { true, 1, 52, 0.5814062357f } } },
    { "right-up", Phase::Up, { 114.2f, 60.6f }, false, 49, -1, { { false, 1, 52, 0.5775937438f } } },
    { "right-leave", Phase::Leave, { 350.0f, 120.0f }, false, 49, -1, {} },
    { "rounded-enter", Phase::Enter, { 91.6f, 20.6f }, false, 49, -1, {} },
    { "rounded-down", Phase::Down, { 91.6f, 20.6f }, false, 49, 49, { { true, 1, 49, 0.09843749553f } } },
    { "rounded-up", Phase::Up, { 91.6f, 20.6f }, false, 49, -1, { { false, 1, 49, 0.06759374589f } } },
    { "rounded-leave", Phase::Leave, { 350.0f, 120.0f }, false, 49, -1, {} }
};

struct HitSample {
    juce::Point<float> position;
    Input::Hit hit;
};

const HitSample hitSamples[] {
    { { 5.0f, 40.0f }, { -1, 0.0f } },
    { { 12.1f, 40.0f }, { 37, 0.7142857313f } },
    { { 89.6f, 40.4f }, { 48, 0.5049999952f } },
    { { 96.2f, 20.6f }, { 49, 0.3678571582f } },
    { { 96.2f, 56.0f }, { 48, 0.6999999881f } },
    { { 96.2f, 55.99f }, { 49, 0.9998214841f } },
    { { 91.6f, 20.6f }, { 48, 0.2574999928f } },
    { { 91.96f, 20.6f }, { 49, 0.3678571582f } },
    { { 100.8f, 20.6f }, { 49, 0.3678571582f } },
    { { 101.0f, 20.6f }, { 50, 0.2574999928f } },
    { { 330.0f, 40.0f }, { -1, 0.0f } },
    { { 350.0f, 120.0f }, { -1, 0.0f } }
};

template<class Driver>
void requireFrozenPointers(Driver& driver, juce::MidiKeyboardState& state, MidiRecorder& recorder) {
    driver.resize(336, 80);
    driver.lowest(36);
    driver.audition(60);
    for (const auto& sample : hitSamples) {
        CAPTURE(sample.position.x, sample.position.y);
        const auto hit = driver.hit(sample.position);
        REQUIRE(hit.note == sample.hit.note);
        REQUIRE(hit.velocity == Catch::Approx(sample.hit.velocity).margin(0.0000001));
    }

    for (const auto& sample : pointerSamples) {
        CAPTURE(sample.id);
        recorder.events.clear();
        driver.pointer(sample.phase, { sample.position, 0, sample.right });
        requireEvents(recorder.events, sample.events);
        REQUIRE(driver.audition() == sample.audition);
        REQUIRE(driver.lowest() == 36);
        REQUIRE(driver.area(48) == juce::Rectangle<float>(84.0f, 0.0f, 12.5f, 80.0f));
        for (int note = 0; note < 128; ++note) {
            REQUIRE(state.isNoteOn(1, note) == (note == sample.down));
        }
    }
}

struct NavigationSample {
    int first;
    float keyX;
    int width;
    int height;
    bool down;
    bool up;
};

const NavigationSample navigationSamples[] {
    { 35, 96.0f, 336, 80, true, true },
    { 35, 96.0f, 336, 80, true, true },
    { 35, 96.0f, 336, 80, true, true },
    { 36, 84.0f, 336, 80, true, true },
    { 48, 0.0f, 336, 80, true, true },
    { 36, 84.0f, 336, 80, true, true },
    { 81, -228.0f, 336, 80, true, false },
    { 81, -228.0f, 200, 60, true, true },
    { 0, 336.0f, 1200, 80, false, false },
    { 0, 336.0f, 336, 80, false, true }
};

template<class Driver>
void requireFrozenNavigation(Driver& driver, MidiRecorder& recorder) {
    size_t index = 0;
    auto check = [&] {
        const auto& sample = navigationSamples[index++];
        CAPTURE(index);
        REQUIRE(driver.lowest() == sample.first);
        REQUIRE(driver.area(48) == juce::Rectangle<float>(sample.keyX, 0.0f, 12.5f, float(sample.height)));
        REQUIRE(driver.arrowVisible(0) == sample.down);
        REQUIRE(driver.arrowVisible(1) == sample.up);
        REQUIRE(driver.arrowBounds(0) == juce::Rectangle<int>(0, 0, 12, sample.height));
        REQUIRE(driver.arrowBounds(1) == juce::Rectangle<int>(sample.width - 12, 0, 12, sample.height));
        REQUIRE(recorder.events.empty());
    };
    recorder.events.clear();
    for (const auto delta : { juce::Point<float>(0.025f, 0.7f), juce::Point<float>(0.025f, 0.0f),
                              juce::Point<float>(0.0f, 0.025f), juce::Point<float>(0.0f, 0.075f) }) {
        driver.wheel(delta.x, delta.y);
        check();
    }
    driver.scroll(1);
    check();
    driver.scroll(-1);
    check();
    driver.lowest(127);
    check();
    driver.resize(200, 60);
    check();
    driver.resize(1200, 80);
    check();
    driver.resize(336, 80);
    driver.lowest(0);
    check();
}

void prepare(Input& input) {
    input.resize(336, 80);
    input.setLowestVisibleKey(36.0f);
}

}

TEST_CASE("Shared keyboard input retains the actual original pointer and scroll oracle", "[cycle][keyboard][input]") {
    juce::MidiKeyboardState state;
    MidiRecorder recorder(state);
    Input input(state);
    CoreDriver driver { input };
    requireFrozenPointers(driver, state, recorder);
    requireFrozenNavigation(driver, recorder);
}

TEST_CASE("Original Component facade consumes the shared input through actual virtual handlers", "[cycle][keyboard][original]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    juce::MidiKeyboardState state;
    MidiRecorder recorder(state);
    MidiKeyboard keyboard(&repo, state, juce::KeyboardComponentBase::horizontalKeyboard);
    keyboard.setVisible(true);
    OriginalDriver driver { keyboard };
    requireFrozenPointers(driver, state, recorder);
    requireFrozenNavigation(driver, recorder);
    REQUIRE(keyboard.getNumChildComponents() == 2);
    REQUIRE(dynamic_cast<juce::Button*>(keyboard.getChildComponent(0)) != nullptr);
    REQUIRE(dynamic_cast<juce::Button*>(keyboard.getChildComponent(1)) != nullptr);
}

TEST_CASE("Shared keyboard returns lagged hover feedback and float-admitted audition requests", "[cycle][keyboard][input]") {
    juce::MidiKeyboardState state;
    MidiRecorder recorder(state);
    Input input(state);
    prepare(input);
    input.pointer(Phase::Enter, { { 89.6f, 40.4f } });
    const auto move = input.pointer(Phase::Move, { { 102.4f, 40.4f } });
    REQUIRE(move.feedbackNote == 48);
    REQUIRE(input.hoveredNote() == 50);
    REQUIRE(input.hovered(50));
    REQUIRE_FALSE(input.hovered(48));
    REQUIRE(move.repaintNotes[48]);
    REQUIRE(move.repaintNotes[50]);
    REQUIRE(input.pointer(Phase::Move, { { 102.4f, 40.4f } }).feedbackNote == 50);
    const auto right = input.pointer(Phase::Down, { { 91.6f, 20.6f }, 0, true });
    REQUIRE(right.sampleRetuneNote == 48);
    REQUIRE(input.auditionKey() == 48);
    REQUIRE(input.hoveredNote() == 50);
    REQUIRE(right.repaintNotes[48]);
    REQUIRE(right.repaintNotes[60]);
    REQUIRE(recorder.events.empty());
    const auto drag = input.pointer(Phase::Drag, { { 91.6f, 20.6f }, 0, true });
    REQUIRE_FALSE(drag.sampleRetuneNote.has_value());
    requireEvents(recorder.events, { { true, 1, 49, 0.09843749553f } });
    input.pointer(Phase::Up, { { 91.6f, 20.6f } });
    REQUIRE_FALSE(state.isNoteOn(1, 49));
}

TEST_CASE("Keyboard leave during capture waits for Up without changing the original release velocity", "[cycle][keyboard][input]") {
    juce::MidiKeyboardState state;
    MidiRecorder recorder(state);
    Input input(state);
    prepare(input);
    for (bool earlyLeave : { false, true }) {
        recorder.events.clear();
        input.pointer(Phase::Down, { { 89.6f, 40.4f } });
        if (earlyLeave) {
            input.pointer(Phase::Leave, { { 350.0f, 120.0f } });
            REQUIRE(state.isNoteOn(1, 48));
            REQUIRE(recorder.events.size() == 1);
        }
        input.pointer(Phase::Up, { { 89.6f, 40.4f } });
        if (!earlyLeave) {
            input.pointer(Phase::Leave, { { 350.0f, 120.0f } });
        }
        requireEvents(recorder.events, { { true, 1, 48, 0.25f }, { false, 1, 48, 0.2524999976f } });
        REQUIRE(input.hoveredNote() == -1);
        REQUIRE_FALSE(state.isNoteOn(1, 48));
    }
}

TEST_CASE("Keyboard re-entry during capture preserves a same-key hold until Up", "[cycle][keyboard][input]") {
    juce::MidiKeyboardState state;
    MidiRecorder recorder(state);
    Input input(state);
    prepare(input);
    const Input::Pointer key { { 89.6f, 40.4f } };
    input.pointer(Phase::Down, key);
    input.pointer(Phase::Leave, { { 350.0f, 120.0f } });
    input.pointer(Phase::Enter, key);
    REQUIRE(state.isNoteOn(1, 48));
    requireEvents(recorder.events, { { true, 1, 48, 0.25f } });
    input.pointer(Phase::Drag, key);
    REQUIRE(state.isNoteOn(1, 48));
    requireEvents(recorder.events, { { true, 1, 48, 0.25f } });
    input.pointer(Phase::Up, key);
    requireEvents(recorder.events, { { true, 1, 48, 0.25f }, { false, 1, 48, 0.2524999976f } });
    REQUIRE_FALSE(state.isNoteOn(1, 48));
    REQUIRE(input.hoveredNote() == 48);
}

TEST_CASE("Keyboard cancellation and destruction release only tracked notes at zero velocity", "[cycle][keyboard][input]") {
    juce::MidiKeyboardState state;
    MidiRecorder recorder(state);
    state.noteOn(1, 100, 0.8f);
    state.noteOn(2, 64, 0.7f);
    {
        Input input(state);
        prepare(input);
        input.pointer(Phase::Down, { { 89.6f, 40.4f } });
        input.pointer(Phase::Drag, { { 96.2f, 20.6f } });
        recorder.events.clear();
        const auto cancelled = input.cancelPointers();
        requireEvents(recorder.events, { { false, 1, 49, 0.0f } });
        REQUIRE(cancelled.repaintNotes[49]);
        REQUIRE(input.hoveredNote() == -1);
        REQUIRE(state.isNoteOn(1, 100));
        REQUIRE(state.isNoteOn(2, 64));
        recorder.events.clear();
        input.cancelPointers();
        REQUIRE(recorder.events.empty());
        input.pointer(Phase::Down, { { 89.6f, 40.4f } });
        recorder.events.clear();
    }
    requireEvents(recorder.events, { { false, 1, 48, 0.0f } });
    REQUIRE(state.isNoteOn(1, 100));
    REQUIRE(state.isNoteOn(2, 64));
}

TEST_CASE("Shared keyboard deliberately retains the original source-index inconsistency", "[cycle][keyboard][input]") {
    juce::MidiKeyboardState state;
    Input input(state);
    prepare(input);
    input.pointer(Phase::Enter, { { 89.6f, 40.4f }, 3 });
    REQUIRE(input.hoveredNote(3) == 48);
    REQUIRE(input.hoveredNote(0) == -1);
    input.pointer(Phase::Down, { { 89.6f, 40.4f }, 3 });
    REQUIRE(input.hoveredNote(0) == 48);
    input.pointer(Phase::Up, { { 89.6f, 40.4f }, 3 });
    REQUIRE(state.isNoteOn(1, 48));
    input.pointer(Phase::Up, { { 89.6f, 40.4f }, 0 });
    REQUIRE_FALSE(state.isNoteOn(1, 48));
}

TEST_CASE("Keyboard preserves fractional first key while empty geometry admits no notes", "[cycle][keyboard][input]") {
    juce::MidiKeyboardState state;
    MidiRecorder recorder(state);
    Input input(state);
    for (const auto size : { juce::Point<int>(0, 0), juce::Point<int>(336, 0), juce::Point<int>(0, 80) }) {
        input.resize(size.x, size.y);
        for (auto phase : { Phase::Enter, Phase::Move, Phase::Down, Phase::Drag, Phase::Up, Phase::Leave }) {
            input.pointer(phase, { { 90.0f, 40.0f } });
        }
        REQUIRE(input.hitTest({ 90.0f, 40.0f }).note == -1);
        REQUIRE(recorder.events.empty());
        REQUIRE(input.frame().keys[48].isEmpty());
    }
    prepare(input);
    input.wheel(0.025f, 0.7f);
    REQUIRE(input.lowestVisibleKey() == Catch::Approx(35.7f));
    input.wheel(0.025f, 0.0f);
    REQUIRE(input.lowestVisibleKey() == Catch::Approx(35.4f));
    input.wheel(0.0f, 0.025f);
    REQUIRE(input.lowestVisibleKey() == Catch::Approx(35.7f));
    input.wheel(0.0f, 0.075f);
    REQUIRE(input.lowestVisibleKey() == Catch::Approx(36.6f));
    input.pointer(Phase::Down, { { 89.6f, 40.4f } });
    input.resize(0, 0);
    recorder.events.clear();
    input.pointer(Phase::Up, { { 350.0f, 120.0f } });
    requireEvents(recorder.events, { { false, 1, 48, 0.0f } });
}

TEST_CASE("Keyboard movement work is bounded and independent of unrelated sources and external notes", "[cycle][keyboard][input][cost]") {
    auto measure = [](int unrelatedSources) {
        juce::MidiKeyboardState state;
        Input input(state);
        prepare(input);
        for (int index = 1; index <= unrelatedSources; ++index) {
            input.pointer(Phase::Enter, { { 102.4f, 40.4f }, index });
            state.noteOn(2, index, 0.5f);
        }
        const auto before = input.workCounts();
        input.pointer(Phase::Down, { { 89.6f, 40.4f } });
        input.pointer(Phase::Drag, { { 96.2f, 20.6f } });
        input.pointer(Phase::Drag, { { 96.2f, 40.4f } });
        input.pointer(Phase::Up, { { 350.0f, 120.0f } });
        const auto after = input.workCounts();
        REQUIRE(after.geometryBuilds == before.geometryBuilds);
        REQUIRE(after.midiCommands - before.midiCommands == 4);
        REQUIRE(after.hitTests - before.hitTests == 7);
        REQUIRE(after.keyVisits - before.keyVisits <= 7 * 128);
        return after.keyVisits - before.keyVisits;
    };
    REQUIRE(measure(0) == measure(24));
}
