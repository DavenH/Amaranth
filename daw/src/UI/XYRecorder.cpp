#include "UI/XYRecorder.h"

namespace Daw {

using namespace juce;

XYRecorder::XYRecorder(Session& owner, Image wash) :
        session(owner)
    ,   texture(wash) {
    setName("XY automation");
    setMouseClickGrabsKeyboardFocus(false);
    setTheme(fold);
    arm.onClick = [this] { toggleArm(); };
    for (auto* button : std::initializer_list<TextButton*> { &arm, &axes[0].selector, &axes[1].selector }) {
        addAndMakeVisible(button);
        button->setMouseClickGrabsKeyboardFocus(false);
        button->setWantsKeyboardFocus(false);
    }
    for (int i = 0; i < 2; ++i) {
        auto& button = axes[i].selector;
        button.setName(i == 0 ? "X controller" : "Y controller");
        button.onClick = [this, i] { choose(i); };
    }
}

XYRecorder::~XYRecorder() {
    cancel();
}

void XYRecorder::setTheme(const Theme& theme) {
    palette = theme;
    arm.setColour(TextButton::textColourOffId, palette.destructive);
    arm.setColour(TextButton::buttonOnColourId, palette.meterPlum);
    axes[0].selector.setColour(TextButton::textColourOffId, palette.copper);
    axes[1].selector.setColour(TextButton::textColourOffId, palette.focus);
    curves = {};
    repaint();
}

void XYRecorder::bind(Tree target, Tree selection) {
    if (selection.getParent() != target) {
        selection = {};
    }
    if (project != session.project()) {
        mappings.clear();
        project = session.project();
    }
    const bool changed = target != track || selection != clip;
    if (!changed && revision == session.revision()) {
        return;
    }
    cancel();
    track = target;
    clip = selection;
    if (changed) {
        arm.setToggleState(false, dontSendNotification);
        arm.setTooltip("Arm XY recording\tR");
    }
    if (!track.isValid()) {
        revision = session.revision();
        curves = {};
        for (auto& axis : axes) {
            axis.lane = {};
        }
        stopTimer();
        return;
    }
    if (changed) {
        const String id = track["id"];
        cc = mappings.try_emplace(id, Mapping { 1, 11 }).first->second;
        const int lane = laneOf(clip);
        if (lane >= 0) {
            if (lane == cc[1]) {
                std::swap(cc[0], cc[1]);
            }
            cc[0] = lane;
        }
    }
    const auto extent = Range<double>::withStartAndLength((double) clip["startBeat"], (double) clip["lengthBeats"]);
    if (changed || extent != clipWindow) {
        clipWindow = extent;
        const double bar = std::floor(session.audibleBeat() / 4.) * 4.;
        window = clip.isValid() ? extent : Range<double>::withStartAndLength(bar, 16.);
    }
    reload();
    startTimerHz(60);
}

void XYRecorder::reload() {
    revision = session.revision();
    scale = 60. / (double) project["tempo"];
    mappings[track["id"].toString()] = cc;
    for (int i = 0; i < 2; ++i) {
        auto& axis = axes[i];
        axis.lane.bind(track, cc[i]);
        const auto label = controllerLabel(cc[i], false, track);
        axis.selector.setButtonText((i == 0 ? "X    " : "Y    ") + label + String::fromUTF8("   ▾"));
    }
    curves = {};
    lastBeat = -1.;
    timerCallback();
    repaint();
}

void XYRecorder::choose(int i) {
    auto menu = controllerMenu([safe = SafePointer<XYRecorder>(this), i, target = track](int controller) {
        if (safe && safe->track == target && controller != safe->cc[1 - i]) {
            safe->cancel();
            safe->cc[i] = controller;
            safe->reload();
        }
    }, cc[i], cc[1 - i]);
    auto& button = axes[i].selector;
    menu.setLookAndFeel(&button.getLookAndFeel());
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&button)
            .withTargetScreenArea(button.getScreenBounds()).withDeletionCheck(*this));
}

void XYRecorder::toggleArm() {
    finish();
    arm.setToggleState(!arm.getToggleState(), dontSendNotification);
    arm.setTooltip(arm.getToggleState() ? "Disarm XY recording\tR" : "Arm XY recording\tR");
    repaint();
}

double XYRecorder::seconds() const {
    return session.audio().position.load() * scale;
}

void XYRecorder::timerCallback() {
    auto& audio = session.audio();
    if (active && (revision != session.revision() || session.busy())) {
        cancel();
        notice("Project changed during XY gesture");
        return;
    }
    if (active && arm.getToggleState()) {
        if (audio.transportPass != pass || !audio.playing) {
            finish();
            return;
        }
        if (seconds() - lastMotion >= AutomationTake::holdSeconds) {
            sample(seconds());
        }
    }
    const double beat = session.audibleBeat();
    if (!active && !audio.playing && beat == lastBeat) {
        return;
    }
    lastBeat = beat;
    if (audio.playing && !scrubbing && !window.contains(beat)) {
        const double length = window.getLength();
        const double page = std::floor((beat - window.getStart()) / length);
        window = window.movedToStartAt(jmax(0., window.getStart() + page * length));
        curves = {};
    }
    if (!active) {
        for (auto& axis : axes) {
            axis.value = axis.lane.valueAt(beat * scale);
        }
    }
    repaint();
}

void XYRecorder::mouseDown(const MouseEvent& e) {
    if (ruler.contains(e.getPosition())) {
        scrubbing = true;
        mouseDrag(e);
        return;
    }
    if (!pad.expanded(9).contains(e.getPosition()) || session.busy() || revision != session.revision()) {
        return;
    }
    if (arm.getToggleState() && !session.audio().playing) {
        notice("Start playback to record XY automation");
        return;
    }
    if (!arm.getToggleState() && !session.audio().playing) {
        const auto error = session.startDevice();
        if (error.isNotEmpty()) {
            notice(error);
            return;
        }
    }
    pass = session.audio().transportPass;
    active = true;
    update(e);
}

void XYRecorder::mouseDrag(const MouseEvent& e) {
    if (scrubbing) {
        const double progress = jlimit(0., 1., (e.position.x - ruler.getX()) / (double) ruler.getWidth());
        session.audio().seek(window.getStart() + progress * window.getLength(), session.audio().playing);
    } else if (active) {
        if (arm.getToggleState() && (pass != session.audio().transportPass || !session.audio().playing)) {
            finish();
        } else {
            update(e);
        }
    }
}

void XYRecorder::mouseUp(const MouseEvent& e) {
    scrubbing = false;
    if (active) {
        mouseDrag(e);
        finish();
    }
}

void XYRecorder::update(const MouseEvent& event) {
    auto& audio = session.audio();
    axes[0].value = jlimit(0, 127, roundToInt(127.f * (event.position.x - pad.getX()) / pad.getWidth()));
    axes[1].value = jlimit(0, 127, roundToInt(127.f * (pad.getBottom() - event.position.y) / pad.getHeight()));
    audio.monitor(track["id"], cc[0], axes[0].value, cc[1], axes[1].value);
    if (arm.getToggleState()) {
        lastMotion = axes[0].take.timestamp(seconds(), event.getLengthOfMousePress() * 0.001,
                audio.blockSize() / audio.sampleRate());
        sample(lastMotion);
    }
    repaint();
}

void XYRecorder::sample(double time) {
    for (int i = 0; i < 2; ++i) {
        axes[i].take.sample({ cc[i], axes[i].value, time });
    }
}

void XYRecorder::cancel() {
    scrubbing = false;
    if (active) {
        session.audio().monitor(track["id"], cc[0], -1, cc[1], -1);
        active = false;
        lastBeat = -1.;
        for (auto& axis : axes) {
            axis.take = {};
            axis.trace = {};
        }
        repaint();
    }
}

void XYRecorder::finish() {
    if (!active || !arm.getToggleState()) {
        cancel();
        return;
    }
    if (session.revision() != revision || !track.isAChildOf(session.project()) || session.busy()) {
        cancel();
        notice("Project changed during XY recording");
        return;
    }
    Array<var> commands;
    for (const auto& axis : axes) {
        axis.lane.appendEdits(commands, axis.take);
    }
    const auto response = session.dispatch(object({ { "type", "batch" }, { "commands", commands },
            { "keepSelection", true } }));
    cancel();
    if (!(bool) response["ok"]) {
        notice(response["message"]);
    } else {
        reload();
    }
}

}
