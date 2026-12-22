#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

void Workspace::stepTrack(int direction) {
    if (tracks.empty()) {
        return;
    }
    auto current = std::find(tracks.begin(), tracks.end(), selectedTrack());
    const int index = jlimit(0, (int) tracks.size() - 1, (int) (current - tracks.begin()) + direction);
    auto track = tracks[(size_t) index];
    currentTrack = track["id"].toString();
    const int visible = jmax(1, (timeline.getHeight() - ruler) / trackHeight());
    firstRow = jlimit(jmax(0, index - visible + 1), index, firstRow);
    const double beat = boundClip.isValid() ? (double) boundClip["startBeat"] : session.audio().position.load();
    String id;
    for (auto clip : track) {
        const double start = clip["startBeat"];
        if (clip.hasType("clip") && start <= beat && beat < start + (double) clip["lengthBeats"]) {
            id = clip["id"].toString();
            break;
        }
    }
    send(object({ { "type", "selectClip" }, { "clipId", id } }));
}

bool Workspace::keyPressed(const KeyPress& key) {
    const auto mods = key.getModifiers();
    const bool cmd = mods.isCommandDown() || mods.isCtrlDown();
    const auto code = key.getKeyCode();
    const auto letter = CharacterFunctions::toUpperCase((juce_wchar) code);
    const bool editing = roll && roll->hasKeyboardFocus(true);
    if (cmd && (letter == 'Z' || letter == 'Y')) {
        simple(mods.isShiftDown() || letter == 'Y' ? "redo" : "undo");
    } else if (cmd && letter == 'S' && !mods.isShiftDown()) {
        save();
    } else if (cmd && (letter == 'S' || letter == 'O')) {
        choose(letter == 'S' ? "saveProject" : "openProject");
    } else if (cmd && letter == 'N') {
        newProjectPrompt();
    } else if (cmd && letter == 'T') {
        add.triggerClick();
    } else if (cmd && letter == 'R') {
        renderOptions();
    } else if (key == KeyPress::spaceKey) {
        togglePlay();
    } else if (key == KeyPress::escapeKey) {
        mode = Mode::Dock;
        resized();
        if (isShowing()) {
            grabKeyboardFocus();
        }
    } else if (key == KeyPress::tabKey && roll && isShowing()) {
        if (editing) {
            grabKeyboardFocus();
        } else if (roll->isShowing()) {
            roll->grabKeyboardFocus();
        }
    } else if (!cmd && letter == 'L') {
        toggleLoop();
    } else if (!cmd && letter == 'F') {
        focus.triggerClick();
    } else if (!cmd && (letter == 'M' || letter == 'S') && selectedTrack().isValid()) {
        const String property = letter == 'M' ? "mute" : "solo";
        setMix(selectedTrack(), property, !(bool) selectedTrack()[property]);
    } else if (cmd && letter == 'D' && boundClip.isValid()) {
        send(object({ { "type", "duplicateClip" }, { "clipId", boundId } }));
    } else if (cmd && letter == 'E' && boundClip.isValid()) {
        send(object({ { "type", "splitClip" }, { "clipId", boundId }, { "startBeat", session.audio().position.load() } }));
    } else if (code == '+' || code == '=' || code == '-') {
        zoomTimeline(code == '-' ? 0.5 : 2., 0.5);
    } else if (editing) {
        return false;
    } else if ((key == KeyPress::backspaceKey || key == KeyPress::deleteKey) && boundClip.isValid()) {
        send(object({ { "type", "deleteClip" }, { "clipId", boundId } }));
    } else if (key == KeyPress::upKey || key == KeyPress::downKey) {
        stepTrack(code == KeyPress::upKey ? -1 : 1);
    } else if (mods.isShiftDown() && boundClip.isValid() && (code == KeyPress::leftKey || code == KeyPress::rightKey)) {
        const auto beat = (double) boundClip["startBeat"] + (code == KeyPress::leftKey ? -0.25 : 0.25);
        send(object({ { "type", "moveClip" }, { "clipId", boundId }, { "startBeat", jmax(0., beat) } }));
    } else if (key == KeyPress::leftKey || key == KeyPress::rightKey || key == KeyPress::homeKey
            || key == KeyPress::endKey || key == KeyPress::backspaceKey || key == KeyPress::returnKey) {
        double beat = 0.;
        if (key == KeyPress::endKey) {
            beat = endBeat(session.project());
        } else if (key == KeyPress::leftKey || key == KeyPress::rightKey) {
            beat = jmax(0., session.audio().position.load() + (key == KeyPress::leftKey ? -4. : 4.));
        }
        send(object({ { "type", "seek" }, { "beat", beat } }));
        if (beat < firstBeat || beat >= firstBeat + span) {
            firstBeat = jmax(0., beat - span * 0.25);
        }
    } else {
        return false;
    }
    return true;
}

}
