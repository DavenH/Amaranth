#include "UI/AutomationRecorder.h"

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

void AutomationRecorder::setTheme(const Theme& theme) {
    palette = theme;
    updateArm();
    repaint();
}

void AutomationRecorder::updateArm() {
    const bool armed = arm.getToggleState();
    arm.setColour(TextButton::textColourOffId, armed ? palette.destructive : palette.meterRose);
    arm.setColour(TextButton::buttonOnColourId, palette.meterPlum);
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

void AutomationRecorder::bind(Tree target, Phrase sequence) {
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
    source = std::move(sequence);
    AutomationTake::sort(source.controls);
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
        } else if (time - lastMotion >= AutomationTake::holdSeconds) {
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
    const double block = session.audio().blockSize() / session.audio().sampleRate();
    const double time = take.timestamp(seconds(), event.getLengthOfMousePress() * 0.001, block);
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
    const auto response = session.dispatch(take.edit(clip, source.controls, source.tempoBpm));
    cancel();
    if (!(bool) response["ok"]) {
        notice(response["message"]);
    }
}

void AutomationRecorder::paint(Graphics& g) {
    const auto tint = writing() ? palette.destructive : arm.getToggleState() ? palette.meterRose : palette.mutedText;
    const float y = getHeight() - 8.f - (getHeight() - 44.f) * value / 127.f;
    g.setColour(palette.canvasBackground);
    g.fillRoundedRectangle(22.f, 34.f, 8.f, getHeight() - 40.f, 4.f);
    g.setColour(tint);
    g.fillRoundedRectangle(24.f, y, 4.f, getHeight() - 6.f - y, 2.f);
    g.setColour(palette.divider);
    g.fillRoundedRectangle(10.f, y - 6.f, 32.f, 12.f, 3.f);
    g.setColour(tint);
    g.fillRoundedRectangle(11.f, y - 5.f, 30.f, 10.f, 2.f);
    g.setColour(palette.canvasBackground);
    g.drawHorizontalLine(roundToInt(y), 13.f, 39.f);
}

}
