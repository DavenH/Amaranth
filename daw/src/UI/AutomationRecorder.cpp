#include "UI/AutomationRecorder.h"
#include "UI/Palette.h"

namespace Daw {

using namespace juce;

AutomationRecorder::AutomationRecorder(Session& owner) : session(owner) {
    setName("Automation fader");
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    arm.setBounds(11, 1, 30, 28);
    arm.setWantsKeyboardFocus(false);
    arm.setMouseClickGrabsKeyboardFocus(false);
    arm.onClick = [this] { toggleArm(); };
    addAndMakeVisible(arm);
    updateArm();
}

AutomationRecorder::~AutomationRecorder() {
    cancel();
    stopTimer();
}

void AutomationRecorder::updateArm() {
    const bool armed = arm.getToggleState();
    arm.setColour(TextButton::textColourOffId, armed ? Palette::destructive : Palette::meterRose);
    arm.setColour(TextButton::buttonOnColourId, Palette::meterPlum);
    arm.setTooltip(armed ? "Disarm automation (R)" : "Arm automation (R)");
    setMouseCursor(armed ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
    setTooltip(armed ? "Drag during playback to overwrite CC " + String(controller)
            : "Arm automation (R) to record this controller");
    repaint();
}

void AutomationRecorder::toggleArm() {
    if (controller < 0) {
        notice("Select an automation clip to record");
        return;
    }
    finish();
    arm.setToggleState(!arm.getToggleState(), dontSendNotification);
    updateArm();
}

void AutomationRecorder::bind(Tree target) {
    cancel();
    if (clip != target) {
        arm.setToggleState(false, dontSendNotification);
    }
    clip = target;
    controller = laneOf(clip);
    setVisible(controller >= 0);
    updateArm();
    if (controller < 0) {
        stopTimer();
        source = {};
        original = var();
        return;
    }
    track = clip.getParent()["id"].toString();
    offset = clip["offset"];
    original = clip["cc"];
    source = phrase(clip, session.project()["tempo"]);
    std::stable_sort(source.controls.begin(), source.controls.end(), [](const auto& a, const auto& b) {
        return a.timeSeconds < b.timeSeconds;
    });
    timerCallback();
    startTimerHz(30);
}

double AutomationRecorder::seconds() const {
    const double origin = writing() ? start : (double) clip["startBeat"];
    return (session.audio().position.load() - origin) * 60. / source.tempoBpm;
}

void AutomationRecorder::timerCallback() {
    const auto time = seconds();
    if (writing()) {
        if (!session.audio().playing || pass != session.audio().transportPass) {
            finish();
            return;
        }
        // Mouse positions define the ramp. Polling the previous value between
        // events would turn each drag into a staircase.
        if (time >= source.durationSeconds) {
            take.sample({ controller, value, source.durationSeconds });
            finish();
        } else if (time - lastMotion >= holdSeconds) {
            take.sample({ controller, value, time });
        }
    } else {
        const int current = AutomationTake::valueAt(source.controls, jlimit(0., source.durationSeconds, time));
        if (current != value) {
            value = current;
            repaint();
        }
    }
}

void AutomationRecorder::mouseDown(const MouseEvent& e) {
    if (!arm.getToggleState() || !session.audio().playing) {
        notice("Arm automation and start playback to record");
        return;
    }
    start = clip["startBeat"];
    pass = session.audio().transportPass;
    const double time = seconds();
    if (time < 0. || time >= source.durationSeconds || session.busy()) {
        notice("The playhead must be inside the selected automation clip");
        return;
    }
    startTimerHz(60);
    update(e);
}

void AutomationRecorder::update(const MouseEvent& event) {
    const double clock = seconds();
    double time = clock;
    if (writing()) {
        // Several mouse positions can arrive in one audio block. Retain their
        // spacing while the gesture clock agrees with the transport.
        const double elapsed = event.getLengthOfMousePress() * 0.001;
        const double gesture = take.points().front().timeSeconds + elapsed;
        const double block = session.audio().blockSize() / session.audio().sampleRate();
        if (elapsed > 0. && std::abs(gesture - clock) <= block) {
            time = gesture;
        }
    }
    lastMotion = jlimit(0., source.durationSeconds, time);
    value = jlimit(0, 127, roundToInt(127.f * (getHeight() - 8.f - event.position.y) / (getHeight() - 44.f)));
    take.sample({ controller, value, lastMotion });
    session.audio().monitor(track, controller, value);
    if (auto* editor = getParentComponent()) {
        editor->repaint();
    }
}

void AutomationRecorder::mouseDrag(const MouseEvent& e) {
    if (writing()) {
        if (pass != session.audio().transportPass || !session.audio().playing || seconds() >= source.durationSeconds) {
            timerCallback();
        } else {
            update(e);
        }
    }
}

void AutomationRecorder::mouseUp(const MouseEvent& e) {
    mouseDrag(e);
    finish();
}

void AutomationRecorder::cancel() {
    if (writing()) {
        session.audio().monitor(track, controller, -1);
        take = {};
        startTimerHz(30);
        repaint();
    }
}

void AutomationRecorder::finish() {
    if (!writing()) {
        return;
    }
    if (!clip.isAChildOf(session.project()) || original.getArray() != clip["cc"].getArray()
            || start != (double) clip["startBeat"] || offset != (double) clip["offset"]
            || source.durationSeconds != (double) clip["lengthBeats"] * (60. / source.tempoBpm)
            || source.tempoBpm != (double) session.project()["tempo"]) {
        cancel();
        notice("Automation changed during recording. Take discarded.");
        return;
    }
    Phrase result;
    result.tempoBpm = source.tempoBpm;
    result.controls = take.splice(source.controls, source.durationSeconds);
    for (auto& point : result.controls) {
        point.timeSeconds = jmax(0., point.timeSeconds + offset * 60. / source.tempoBpm);
    }
    const auto response = session.dispatch(object({ { "type", "setCCLane" }, { "clipId", clip["id"] },
            { "cc", events(result)["cc"] }, { "makeUnique", true }, { "keepSelection", true } }));
    cancel();
    if (!(bool) response["ok"]) {
        notice(response["message"]);
    }
}

void AutomationRecorder::paint(Graphics& g) {
    const auto tint = writing() ? Palette::destructive : arm.getToggleState() ? Palette::meterRose : Palette::mutedText;
    const float y = getHeight() - 8.f - (getHeight() - 44.f) * value / 127.f;
    g.setColour(Palette::canvasBackground);
    g.fillRoundedRectangle(22.f, 34.f, 8.f, getHeight() - 40.f, 4.f);
    g.setColour(tint);
    g.fillRoundedRectangle(24.f, y, 4.f, getHeight() - 6.f - y, 2.f);
    g.setColour(Palette::divider);
    g.fillRoundedRectangle(10.f, y - 6.f, 32.f, 12.f, 3.f);
    g.setColour(tint);
    g.fillRoundedRectangle(11.f, y - 5.f, 30.f, 10.f, 2.f);
    g.setColour(Palette::canvasBackground);
    g.drawHorizontalLine(roundToInt(y), 13.f, 39.f);
}

}
