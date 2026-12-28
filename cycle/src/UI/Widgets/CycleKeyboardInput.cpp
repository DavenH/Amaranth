/*
  ==============================================================================

   This file contains code derived from the JUCE framework.
   Copyright (c) Raw Material Software Limited

   JUCE is an open source framework subject to commercial or open source
   licensing.

   By downloading, installing, or using the JUCE framework, or combining the
   JUCE framework with any other source code, object code, content or any other
   copyrightable work, you agree to the terms of the JUCE End User Licence
   Agreement, and all incorporated terms including the JUCE Privacy Policy and
   the JUCE Website Terms of Service, as applicable, which will bind you. If you
   do not agree to the terms of these agreements, we will not license the JUCE
   framework to you, and you must discontinue the installation or download
   process and cease use of the JUCE framework.

   JUCE End User Licence Agreement: https://juce.com/legal/juce-8-licence/
   JUCE Privacy Policy: https://juce.com/juce-privacy-policy
   JUCE Website Terms of Service: https://juce.com/juce-website-terms-of-service/

   Or:

   You may also use this code under the terms of the AGPLv3:
   https://www.gnu.org/licenses/agpl-3.0.en.html

   THE JUCE FRAMEWORK IS PROVIDED "AS IS" WITHOUT ANY WARRANTY, AND ALL
   WARRANTIES, WHETHER EXPRESSED OR IMPLIED, INCLUDING WARRANTY OF
   MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE, ARE DISCLAIMED.

  ==============================================================================
*/

#include <algorithm>
#include <cmath>

#include <UI/Presentation/MidiKeyboardPresentation.h>

#include "CycleKeyboardInput.h"

// Authoritative sources: juce_KeyboardComponentBase.{h,cpp} (horizontal key
// admission, black-first hit testing, fractional firstKey, resize/scroll clamps)
// and juce_MidiKeyboardComponent.cpp (pointer note ownership and MIDI ordering),
// JUCE 8.0.4-dirty, commit 51d11a2be6d5c97ccf12b4e5e827006e19f0555a.
// Cycle's original MidiKeyboard callbacks supply rounded inner down/drag points,
// y gain, lagged feedback, right-down audition and source-0 inner updates.
// The former SDK component input path is replaced, not retained behind a shim.
// Fixed horizontal geometry is shared with MidiKeyboardPresentation; no toolkit
// component, mesh, document, audio preparation or serialization participates.
// Each pointer phase costs O(K + P), as in the original (K <= 128 keys, P sources).

namespace {

constexpr float keyWidth = 12.0f;
constexpr float blackLengthRatio = 0.7f;
constexpr int whiteNotes[] { 0, 2, 4, 5, 7, 9, 11 };
constexpr int blackNotes[] { 1, 3, 6, 8, 10 };

}

CycleKeyboardInput::CycleKeyboardInput(juce::MidiKeyboardState& stateToUse) : state(stateToUse) {
    for (int note = 0; note < 128; ++note) {
        fixedPositions[note] = MidiKeyboardPresentation::keyPosition(note, keyWidth);
        ++work.keyVisits;
    }
    ++work.geometryBuilds;
}

CycleKeyboardInput::~CycleKeyboardInput() {
    cancelPointers();
}

CycleKeyboardInput::Change CycleKeyboardInput::resize(int width, int height) {
    width = juce::jmax(0, width);
    height = juce::jmax(0, height);
    if (currentFrame.width == width && currentFrame.height == height) {
        return {};
    }

    currentFrame.width = width;
    currentFrame.height = height;
    rebuildFrame();
    Change change;
    change.frameChanged = true;
    return change;
}

CycleKeyboardInput::Change CycleKeyboardInput::setLowestVisibleKey(float note) {
    if (!std::isfinite(note)) {
        return {};
    }

    note = juce::jlimit(0.0f, 127.0f, note);
    if (juce::approximatelyEqual(note, firstKey)) {
        return {};
    }

    firstKey = note;
    rebuildFrame();
    Change change;
    change.frameChanged = true;
    return change;
}

CycleKeyboardInput::Change CycleKeyboardInput::scrollOctave(int direction) {
    if (direction == 0) {
        return {};
    }

    const int note = int(firstKey);
    const int octave = direction < 0 ? (note - 1) / 12 : note / 12 + 1;
    return setLowestVisibleKey(float(octave * 12));
}

CycleKeyboardInput::Change CycleKeyboardInput::wheel(float deltaX, float deltaY) {
    const float amount = !juce::approximatelyEqual(deltaX, 0.0f) ? deltaX : -deltaY;
    return setLowestVisibleKey(firstKey - amount * keyWidth);
}

void CycleKeyboardInput::rebuildFrame() {
    ++work.geometryBuilds;
    if (currentFrame.width <= 0 || currentFrame.height <= 0) {
        currentFrame.keys = {};
        currentFrame.scrollDown = {};
        currentFrame.scrollUp = {};
        currentFrame.canScrollDown = false;
        currentFrame.canScrollUp = false;
        return;
    }

    const float origin = fixedPositions[0].getStart();
    const float keyboardEnd = fixedPositions[127].getEnd() - origin;
    if (int(firstKey) != 0 && keyboardEnd <= float(currentFrame.width)) {
        firstKey = 0.0f;
    }

    // JUCE computes down-button visibility before applying its right-end clamp.
    currentFrame.canScrollDown = firstKey > 0.0f;
    const int arrowWidth = juce::jmin(12, currentFrame.width / 2);
    currentFrame.scrollDown = { 0, 0, arrowWidth, currentFrame.height };
    currentFrame.scrollUp = { currentFrame.width - arrowWidth, 0, arrowWidth, currentFrame.height };

    const int lastStartKey = findNote({ keyboardEnd - float(currentFrame.width), 0.0f }, true).note + 1;
    if (lastStartKey >= 0 && int(firstKey) > lastStartKey) {
        firstKey = float(juce::jlimit(0, 127, lastStartKey));
    }

    keyOffset = fixedPositions[int(firstKey)].getStart() - origin;
    const float whiteLength = float(currentFrame.height);
    const float blackLength = whiteLength * blackLengthRatio;
    for (int note = 0; note < 128; ++note) {
        visiblePositions[note] = fixedPositions[note] - keyOffset - origin;
        const auto position = visiblePositions[note];
        const float length = juce::MidiMessage::isMidiNoteBlack(note) ? blackLength : whiteLength;
        currentFrame.keys[note] = { position.getStart(), 0.0f, position.getLength(), length };
        ++work.keyVisits;
    }
    currentFrame.canScrollUp = visiblePositions[127].getStart() > float(currentFrame.width);
}

int CycleKeyboardInput::findKey(float x, const int* pitchClasses, int count, bool unscrolled) const {
    const float origin = fixedPositions[0].getStart();
    for (int octave = 0; octave < 128; octave += 12) {
        for (int index = 0; index < count; ++index) {
            const int note = octave + pitchClasses[index];
            if (note < 128) {
                ++work.keyVisits;
                const auto position = unscrolled ? fixedPositions[note] - origin : visiblePositions[note];
                if (position.contains(x)) {
                    return note;
                }
            }
        }
    }
    return -1;
}

CycleKeyboardInput::Hit CycleKeyboardInput::findNote(juce::Point<float> position, bool unscrolled) const {
    ++work.hitTests;
    const float blackLength = float(currentFrame.height) * blackLengthRatio;
    if (position.y < blackLength) {
        const int note = findKey(position.x, blackNotes, 5, unscrolled);
        if (note >= 0) {
            return { note, juce::jmax(0.0f, position.y / blackLength) };
        }
    }

    const int note = findKey(position.x, whiteNotes, 7, unscrolled);
    if (note >= 0) {
        return { note, juce::jmax(0.0f, position.y / float(currentFrame.height)) };
    }
    return {};
}

CycleKeyboardInput::Hit CycleKeyboardInput::hitTest(juce::Point<float> position) const {
    const juce::Rectangle<float> bounds(0.0f, 0.0f, float(currentFrame.width), float(currentFrame.height));
    if (!bounds.contains(position)
        || (currentFrame.canScrollDown && currentFrame.scrollDown.toFloat().contains(position))
        || (currentFrame.canScrollUp && currentFrame.scrollUp.toFloat().contains(position))) {
        ++work.hitTests;
        return {};
    }
    // Retain the SDK's remappedXYToNote offset round-trip, including float rounding.
    position.x = (position.x + keyOffset) - keyOffset;
    return findNote(position, false);
}

CycleKeyboardInput::Source& CycleKeyboardInput::source(int index) {
    const auto found = std::find_if(sources.begin(), sources.end(), [index](const Source& item) {
        return item.index == index;
    });
    if (found != sources.end()) {
        return *found;
    }

    sources.push_back(Source { index });
    return sources.back();
}

int CycleKeyboardInput::hoveredNote(int sourceIndex) const {
    const auto found = std::find_if(sources.begin(), sources.end(), [sourceIndex](const Source& item) {
        return item.index == sourceIndex;
    });
    return found != sources.end() ? found->over : -1;
}

bool CycleKeyboardInput::hovered(int note) const {
    return note >= 0 && note < 128 && std::any_of(sources.begin(), sources.end(), [note](const Source& item) {
        return item.over == note;
    });
}

bool CycleKeyboardInput::held(int note) const {
    return std::any_of(sources.begin(), sources.end(), [note](const Source& item) {
        return item.down == note;
    });
}

void CycleKeyboardInput::repaintNote(Change& change, int note) {
    if (note >= 0 && note < 128) {
        change.repaintNotes.set(size_t(note));
    }
}

void CycleKeyboardInput::midi(Change& change, bool on, int note, float eventVelocity) {
    ++work.midiCommands;
    repaintNote(change, note);
    if (on) {
        state.noteOn(1, note, eventVelocity);
    } else {
        state.noteOff(1, note, eventVelocity);
    }
}

void CycleKeyboardInput::updateNote(Change& change, juce::Point<float> position, bool down, int sourceIndex) {
    const auto hit = hitTest(position);
    auto& item = source(sourceIndex);
    const int oldDown = item.down;
    const float eventVelocity = useMousePositionForVelocity ? hit.velocity * velocity : velocity;
    if (item.over != hit.note) {
        repaintNote(change, item.over);
        repaintNote(change, hit.note);
        item.over = hit.note;
    }

    if (down && hit.note != oldDown) {
        if (oldDown >= 0) {
            item.down = -1;
            if (!held(oldDown)) {
                midi(change, false, oldDown, eventVelocity);
            }
        }
        if (hit.note >= 0 && !held(hit.note)) {
            midi(change, true, hit.note, eventVelocity);
            item.down = hit.note;
        }
    } else if (!down && oldDown >= 0) {
        item.down = -1;
        if (!held(oldDown)) {
            midi(change, false, oldDown, eventVelocity);
        }
    }
}

void CycleKeyboardInput::press(Change& change, Phase phase, Pointer pointer) {
    const auto admitted = hitTest(pointer.position);
    if (admitted.note < 0) {
        return;
    }

    if (phase == Phase::Down) {
        auto& item = source(pointer.sourceIndex);
        item.captured = true;
        item.deferredLeave.reset();
        if (pointer.rightButton) {
            change = setAuditionKey(admitted.note);
            change.sampleRetuneNote = admitted.note;
            return;
        }
        repaintNote(change, hoveredNote());
    }

    const auto roundedPosition = pointer.position.roundToInt().toFloat();
    velocity = roundedPosition.y / float(currentFrame.height);
    useMousePositionForVelocity = true;
    // Original Cycle callbacks deliberately update source 0, not e.source.
    updateNote(change, roundedPosition, true, 0);
}

void CycleKeyboardInput::leave(Change& change, juce::Point<float> position, int sourceIndex) {
    velocity = 1.0f;
    useMousePositionForVelocity = false;
    updateNote(change, position, false, sourceIndex);
}

void CycleKeyboardInput::release(Change& change, Pointer pointer) {
    auto& item = source(pointer.sourceIndex);
    item.captured = false;
    const auto deferredLeave = item.deferredLeave;
    item.deferredLeave.reset();
    updateNote(change, pointer.position, false, pointer.sourceIndex);
    if (deferredLeave.has_value()) {
        leave(change, *deferredLeave, pointer.sourceIndex);
    }
}

CycleKeyboardInput::Change CycleKeyboardInput::pointer(Phase phase, Pointer pointer) {
    Change change;
    if (pointer.sourceIndex < 0) {
        return change;
    }

    switch (phase) {
        case Phase::Enter: {
            auto& item = source(pointer.sourceIndex);
            item.deferredLeave.reset();
            if (!item.captured) {
                updateNote(change, pointer.position, false, pointer.sourceIndex);
            }
            break;
        }
        case Phase::Move:
            velocity = currentFrame.height > 0 ? float(juce::roundToInt(pointer.position.y)) / float(currentFrame.height) : 0.0f;
            useMousePositionForVelocity = true;
            change.feedbackNote = hoveredNote();
            repaintNote(change, *change.feedbackNote);
            updateNote(change, pointer.position, false, pointer.sourceIndex);
            break;
        case Phase::Down:
        case Phase::Drag:
            press(change, phase, pointer);
            break;
        case Phase::Up:
            release(change, pointer);
            break;
        case Phase::Leave:
            if (auto& item = source(pointer.sourceIndex); item.captured) {
                item.deferredLeave = pointer.position;
            } else {
                leave(change, pointer.position, pointer.sourceIndex);
            }
            break;
    }
    return change;
}

CycleKeyboardInput::Change CycleKeyboardInput::cancelPointers() {
    Change change;
    for (auto& item : sources) {
        repaintNote(change, item.over);
        if (item.down >= 0) {
            midi(change, false, item.down, 0.0f);
        }
        item = Source { item.index };
    }
    return change;
}

CycleKeyboardInput::Change CycleKeyboardInput::setAuditionKey(int note) {
    Change change;
    repaintNote(change, highlightedNote);
    highlightedNote = note;
    repaintNote(change, highlightedNote);
    return change;
}
