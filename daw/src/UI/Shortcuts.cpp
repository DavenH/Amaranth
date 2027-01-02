#include "UI/Workspace.h"
#include "UI/NoteReview.h"

namespace Daw {

using namespace juce;

void Workspace::seekTimeline(double beat) {
    send(object({ { "type", "seek" }, { "beat", beat } }));
    if (beat < firstBeat || beat >= firstBeat + span) {
        firstBeat = jmax(0., beat - span * 0.25);
        repaint(timeline);
    }
}

void Workspace::stepTrack(int direction) {
    if (tracks.empty()) {
        return;
    }
    auto current = std::find(tracks.begin(), tracks.end(), selectedTrack());
    const int index = jlimit(0, (int) tracks.size() - 1, (int) (current - tracks.begin()) + direction);
    auto track = tracks[(size_t) index];
    currentTrack = track["id"].toString();
    const auto lane = std::find_if(rows.begin(), rows.end(), [track](const Lane& row) { return row.track == track; });
    const int target = (int) (lane - rows.begin());
    firstRow = jmin(firstRow, target);
    while (firstRow < target && trackBounds(target).getBottom() > timeline.getBottom()) {
        ++firstRow;
    }
    const double beat = boundClip.isValid() ? (double) boundClip["startBeat"] : session.audibleBeat();
    String id;
    for (auto clip : track) {
        const double start = clip["startBeat"];
        if (clip.hasType("clip") && laneOf(clip) < 0 && start <= beat && beat < start + (double) clip["lengthBeats"]) {
            id = clip["id"].toString();
            break;
        }
    }
    send(object({ { "type", "selectClip" }, { "clipId", id } }));
}

void Workspace::shortcuts() {
    showReport("Keyboard shortcuts",
            "B   Sample browser      Space   Play or pause      Enter   Return to start\n"
            "X   XY pad      R   Arm automation      Esc   Cancel take\n"
            "L   Loop      M   Mute      S   Solo      F   Expand or restore\n"
            "Tab   Switch between arrangement and MIDI editor\n"
            "+ and -   Zoom      Pinch or Cmd-scroll   Zoom at pointer\n\n"
            "Arrangement\n"
            "Drag empty space   Select clips      Shift-drag clip   Duplicate\n"
            "Left or Right   Seek by bar      Up or Down   Select track\n"
            "Shift Left or Right   Nudge clip      Cmd E   Split      Cmd J   Trim to last note\n"
            "Cmd D   Duplicate linked clip      Cmd U   Make unique\n\n"
            "Steps   Drag across to paint or erase, vertically for velocity\n"
            "Swing and Humanize   Shift-drag to fine-tune, double-click to reset\n"
            "Left or Right   Change bar      Up or Down   Adjust velocity\n\n"
            "Piano roll (select all and transpose also work from the arrangement)\n"
            "D   Draw      V   Select      B   Pitch      Shift-drag   Snap semitones      R   Velocity brush\n"
            "E   Expression      Drag the last pitch point horizontally to resize\n"
            "Velocity and Length   Drag to scale selected notes, double-click to reset\n"
            "Esc   Return to Draw      Shift-drag   Add notes to selection\n"
            "Vertical pinch or Shift-pinch   Zoom in pitch\n"
            "Cmd A   Select all notes      Esc   Deselect\n"
            "Arrows   Move notes by grid step or semitone\n"
            "Shift Left or Right   Move selected notes by beat\n"
            "Shift Up or Down   Semitone      Cmd Up or Down   Octave\n"
            "Transpose the selection or all notes if none are selected\n\n"
            "Cmd C, X, V   Copy, cut, paste at playhead\n"
            "Cmd D   Duplicate      Backspace   Delete selection\n"
            "Cmd Z or Shift Cmd Z   Undo or redo      Shift Cmd H   Edit history\n"
            "History   Up or Down to inspect edits      1 Before, 2 After\n"
            "Cmd N, O, S   New, open, save      Shift Cmd S   Save as\n"
            "Cmd T   Add track      Cmd R   Render      Cmd ,   Audio settings");
}

void Workspace::clipboardAction(int key, bool editing) {
    if (key == 'V') {
        const double beat = session.audibleBeat();
        if (editing && !copiedNotes.empty()) {
            const double seconds = jmax(0., beat - (double) boundClip["startBeat"]) * 60 / boundTempo;
            if (!roll->pasteNotes(copiedNotes, seconds)) {
                notice("Notes do not fit at the playhead");
            }
        } else if (copiedClip.isValid() && selectedTrack().isValid()) {
            if (isAudioClip(copiedClip)) {
                send(object({ { "type", "createAudioClip" }, { "trackId", currentTrack },
                        { "path", copiedClip["audioPath"] }, { "startBeat", beat },
                        { "offsetFrames", copiedClip["offsetFrames"] }, { "durationFrames", copiedClip["durationFrames"] },
                        { "gain", copiedClip["gain"] }, { "rootNote", copiedClip["rootNote"] } }));
                return;
            }
            const bool automation = laneOf(copiedClip) >= 0;
            auto command = object({ { "type", automation ? "createAutomationClip" : "createClip" },
                    { "trackId", currentTrack }, { "name", copiedClip["name"] }, { "startBeat", beat },
                    { "lengthBeats", copiedClip["lengthBeats"] }, { "offset", copiedClip.getProperty("offset", 0.) } });
            for (auto key : { "notes", "controller", "slotId", "parameterId", "cc", "swing", "humanize", "timingSeed" }) {
                if (copiedClip.hasProperty(key)) {
                    command.getDynamicObject()->setProperty(key, copiedClip[key]);
                }
            }
            send(command);
        }
    } else if (editing) {
        auto notes = roll->copyNotes();
        if (!notes.empty()) {
            copiedNotes = std::move(notes);
            copiedClip = {};
            if (key == 'X') {
                roll->keyPressed(KeyPress(KeyPress::deleteKey));
            }
        }
    } else if (boundClip.isValid()) {
        copiedClip = boundClip.createCopy();
        copiedNotes = {};
        if (key == 'X') {
            send(object({ { "type", "deleteClip" }, { "clipId", boundId } }));
        }
    }
}

bool Workspace::rollShortcut(const KeyPress& key, bool focused, bool expanded) {
    const auto mods = key.getModifiers();
    const bool cmd = mods.isCommandDown() || mods.isCtrlDown();
    const auto code = key.getKeyCode();
    const auto letter = CharacterFunctions::toUpperCase((juce_wchar) code);
    const bool selectNotes = letter == 'A' && (cmd || mods.isShiftDown());
    const bool transpose = (code == KeyPress::upKey || code == KeyPress::downKey)
            && (mods.isCommandDown() || (!cmd && mods.isShiftDown()));
    const bool notesOnly = (selectNotes || transpose) && !mods.isAltDown();
    // JUCE already offered the key to the focused child before bubbling here.
    if (!focused && !tempo.hasKeyboardFocus(false) && roll && roll->isVisible()
            && (expanded || (notesOnly && laneOf(boundClip) < 0))) {
        if (selectNotes && roll->isShowing()) {
            roll->grabKeyboardFocus();
        }
        if (roll->keyPressed(key)) {
            return true;
        }
    }
    return notesOnly;
}

bool Workspace::keyPressed(const KeyPress& key) {
    if (sampleLane >= 0) {
        if (key == KeyPress::escapeKey) {
            closeKitBrowser();
        }
        return true;
    }
    const auto mods = key.getModifiers();
    const bool cmd = mods.isCommandDown() || mods.isCtrlDown();
    const auto code = key.getKeyCode();
    const auto letter = CharacterFunctions::toUpperCase((juce_wchar) code);
    if (cmd && mods.isShiftDown() && letter == 'H') {
        toggleEditHistory();
        return true;
    }
    const bool reviewing = review && review->isVisible() && (!review->browsing() || review->hasKeyboardFocus(true)
            || !hasKeyboardFocus(true) || key == KeyPress::escapeKey);
    const bool undoRedo = reviewing && review->browsing() && cmd && (letter == 'Z' || letter == 'Y');
    const bool fileCommand = cmd && (letter == 'S' || letter == 'O' || letter == 'N');
    if (reviewing && !undoRedo && !fileCommand && key != KeyPress::spaceKey) {
        review->keyPressed(key);
        return true;
    }
    const bool focused = roll && roll->hasKeyboardFocus(true);
    const bool expanded = mode == Mode::Roll && roll && roll->isVisible();
    const bool editing = focused || expanded;
    if (!reviewing && rollShortcut(key, focused, expanded)) {
        return true;
    }
    if (!cmd && letter == 'B' && !tempo.hasKeyboardFocus(false)) {
        toggleSamples();
        return true;
    }
    if (samples.getToggleState() && key == KeyPress::escapeKey) {
        toggleSamples();
        return true;
    }
    if (key == KeyPress::escapeKey && gesture == Gesture::Loop) {
        gesture = Gesture::None;
        repaint(timeline);
        return true;
    }
    if (key == KeyPress::escapeKey && pad.touching()) {
        pad.cancel();
        return true;
    }
    if (key == KeyPress::escapeKey && !recorder.preview().empty()) {
        recorder.cancel();
        trace = {};
        return true;
    }
    if (cmd && code == ',') {
        audioSettings();
    } else if (code == '?' || key.getTextCharacter() == '?') {
        shortcuts();
    } else if (cmd && (letter == 'C' || letter == 'X' || letter == 'V')) {
        clipboardAction((int) letter, editing);
    } else if (cmd && (letter == 'Z' || letter == 'Y')) {
        simple(mods.isShiftDown() || letter == 'Y' ? "redo" : "undo");
    } else if (cmd && letter == 'S' && !mods.isShiftDown()) {
        save();
    } else if (cmd && (letter == 'S' || letter == 'O')) {
        choose(letter == 'S' ? "saveProject" : "openProject");
    } else if (cmd && letter == 'N') {
        newProjectPrompt();
    } else if (cmd && letter == 'T') {
        addPlugin.triggerClick();
    } else if (cmd && letter == 'R') {
        renderOptions();
    } else if (key == KeyPress::returnKey) {
        seekTimeline(0.);
    } else if (key == KeyPress::spaceKey) {
        togglePlay();
    } else if (key == KeyPress::escapeKey) {
        if (selection.size() > 1 && boundClip.isValid()) {
            selection = { { boundId, boundClip } };
            repaint(timeline);
        }
        mode = Mode::Dock;
        resized();
        if (isShowing()) {
            grabKeyboardFocus();
        }
    } else if (key == KeyPress::tabKey && steps.isShowing()) {
        if (steps.hasKeyboardFocus(false)) {
            grabKeyboardFocus();
        } else {
            steps.grabKeyboardFocus();
        }
    } else if (key == KeyPress::tabKey && roll && roll->isShowing()) {
        if (focused && !expanded) {
            grabKeyboardFocus();
        } else {
            roll->grabKeyboardFocus();
        }
    } else if (!cmd && letter == 'X') {
        if (xy.isVisible()) {
            xy.triggerClick();
        }
    } else if (!cmd && letter == 'R') {
        if (pad.isVisible()) {
            pad.toggleArm();
        } else {
            recorder.toggleArm();
        }
    } else if (!cmd && letter == 'L') {
        toggleLoop();
    } else if (!cmd && letter == 'F') {
        if (focus.isVisible()) {
            focus.triggerClick();
        }
    } else if (!cmd && (letter == 'M' || letter == 'S')) {
        if (auto track = selectedTrack(); track.isValid()) {
            const String property = letter == 'M' ? "mute" : "solo";
            setMix(track, property, !(bool) track[property]);
        }
    } else if (cmd && letter == 'D') {
        if (!editing && boundClip.isValid()) {
            duplicateClip(boundId);
        }
    } else if (cmd && letter == 'U') {
        if (boundClip.hasProperty("patternId")) {
            send(object({ { "type", "makeClipUnique" }, { "clipId", boundId } }));
        }
    } else if (cmd && letter == 'J') {
        trimToLastNote(locate(session.project(), session.selection()));
    } else if (cmd && letter == 'E') {
        if (boundClip.isValid()) {
            send(object({ { "type", "splitClip" }, { "clipId", boundId }, { "startBeat", session.audibleBeat() } }));
        }
    } else if (code == '+' || code == '=' || code == '-') {
        zoomTimeline(code == '-' ? 0.5 : 2., 0.5);
    } else if (key == KeyPress::backspaceKey || key == KeyPress::deleteKey) {
        // The roll can still be bound to the previous clip until the next UI update.
        if (!editing && session.selection().isNotEmpty()) {
            send(object({ { "type", "deleteClip" }, { "clipId", session.selection() } }));
        }
    } else {
        return !editing && arrangementNavigation(key);
    }
    return true;
}

bool Workspace::arrangementNavigation(const KeyPress& key) {
    const auto code = key.getKeyCode();
    if (key == KeyPress::upKey || key == KeyPress::downKey) {
        stepTrack(code == KeyPress::upKey ? -1 : 1);
    } else if (key.getModifiers() == ModifierKeys::shiftModifier
            && (code == KeyPress::leftKey || code == KeyPress::rightKey)) {
        if (boundClip.isValid()) {
            placement.prepare(selection);
            moveSelection(placement.nearest(code == KeyPress::leftKey ? -0.25 : 0.25));
        }
    } else if (key == KeyPress::leftKey || key == KeyPress::rightKey) {
        seekTimeline(jmax(0., session.audibleBeat() + (key == KeyPress::leftKey ? -4. : 4.)));
    } else if (key == KeyPress::homeKey || key == KeyPress::endKey) {
        seekTimeline(key == KeyPress::homeKey ? 0. : endBeat(session.project()));
    } else {
        return false;
    }
    return true;
}

}
