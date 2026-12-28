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

#include <App/SingletonRepo.h>
#include <Binary/Images.h>
#include <Definitions.h>
#include <UI/Presentation/MidiKeyboardPresentation.h>

#include "MidiKeyboard.h"
#include "../../Audio/SampleUtils.h"
#include "../Panels/Console.h"

// Background/shadow and octave paint ordering retain the horizontal paths from
// juce_MidiKeyboardComponent.cpp and juce_KeyboardComponentBase.cpp, JUCE
// 8.0.4-dirty, commit 51d11a2be6d5c97ccf12b4e5e827006e19f0555a.
// All interaction policy lives in CycleKeyboardInput, not this Component facade.

class MidiKeyboard::ScrollButton final : public juce::Button {
public:
    ScrollButton(MidiKeyboard& keyboard, int scrollDirection) :
            juce::Button    ({})
        ,   owner           (keyboard)
        ,   direction       (scrollDirection) {
        setWantsKeyboardFocus(false);
    }

    void clicked() override {
        owner.apply(owner.input.scrollOctave(direction));
    }

    void paintButton(juce::Graphics& graphics, bool over, bool down) override {
        MidiKeyboardPresentation::drawScrollButton(graphics, getWidth(), getHeight(), over, down, direction > 0);
    }

private:
    MidiKeyboard& owner;
    int direction;
};

MidiKeyboard::MidiKeyboard(SingletonRepo* repo, juce::MidiKeyboardState& state, Orientation orientation) :
        SingletonAccessor   (repo, "MidiKeyboard")
    ,   keyboardState       (state)
    ,   input               (state)
    ,   keys                (juce::PNGImageFormat::loadFrom(Images::keys2_png, Images::keys2_pngSize))
    ,   scrollDown          (std::make_unique<ScrollButton>(*this, -1))
    ,   scrollUp            (std::make_unique<ScrollButton>(*this, 1)) {
    jassert(orientation == juce::KeyboardComponentBase::horizontalKeyboard);
    juce::ignoreUnused(orientation);
    jassert(!keys.isNull());
    addChildComponent(*scrollDown);
    addChildComponent(*scrollUp);
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    colourChanged();
    keyboardState.addListener(this);
    startTimerHz(20);
}

MidiKeyboard::~MidiKeyboard() {
    stopTimer();
    keyboardState.removeListener(this);
    input.cancelPointers();
}

juce::String MidiKeyboard::getText(int note) {
    return MidiKeyboardPresentation::noteName(note);
}

int MidiKeyboard::noteAt(juce::Point<float> position) {
    return input.hitTest(position).note;
}

MidiKeyboard::NoteAndVelocity MidiKeyboard::getNoteAndVelocityAtPosition(juce::Point<float> position) const {
    return input.hitTest(position);
}

juce::Rectangle<float> MidiKeyboard::getRectangleForKey(int note) const {
    return note >= 0 && note < 128 ? input.frame().keys[note] : juce::Rectangle<float>();
}

bool MidiKeyboard::isNoteOn(int noteNumber) const {
    return noteNumber >= 0 && noteNumber < 128 && keyboardState.isNoteOn(1, noteNumber);
}

void MidiKeyboard::setAuditionKey(int key) {
    apply(input.setAuditionKey(key));
}

void MidiKeyboard::setLowestVisibleKey(int note) {
    apply(input.setLowestVisibleKey(float(note)));
}

void MidiKeyboard::resized() {
    apply(input.resize(getWidth(), getHeight()));
}

void MidiKeyboard::colourChanged() {
    setOpaque(findColour(juce::MidiKeyboardComponent::whiteNoteColourId).isOpaque());
    repaint();
}

void MidiKeyboard::drawBackground(juce::Graphics& graphics) {
    graphics.fillAll(findColour(juce::MidiKeyboardComponent::whiteNoteColourId));
    const float keyboardWidth = input.frame().keys[127].getRight();
    const auto shadow = findColour(juce::MidiKeyboardComponent::shadowColourId);
    if (!shadow.isTransparent()) {
        graphics.setGradientFill({ shadow, { 0.0f, 0.0f }, shadow.withAlpha(0.0f), { 0.0f, 5.0f }, false });
        graphics.fillRect(0.0f, 0.0f, keyboardWidth, 5.0f);
    }

    const auto separator = findColour(juce::MidiKeyboardComponent::keySeparatorLineColourId);
    if (!separator.isTransparent()) {
        graphics.setColour(separator);
        graphics.fillRect(0.0f, float(getHeight()) - 1.0f, keyboardWidth, 1.0f);
    }
}

void MidiKeyboard::drawKey(juce::Graphics& graphics, int note, bool black) {
    if (note < 128) {
        MidiKeyboardPresentation::drawKey(graphics, keys, input.frame().keys[note], black,
            keyboardState.isNoteOnForChannels(0xffff, note), input.hovered(note), note == input.auditionKey());
    }
}

void MidiKeyboard::paint(juce::Graphics& graphics) {
    drawBackground(graphics);
    for (int octave = 0; octave < 128; octave += 12) {
        for (const int pitchClass : { 0, 2, 4, 5, 7, 9, 11 }) {
            drawKey(graphics, octave + pitchClass, false);
        }
        for (const int pitchClass : { 1, 3, 6, 8, 10 }) {
            drawKey(graphics, octave + pitchClass, true);
        }
    }
}

void MidiKeyboard::repaintNote(int note) {
    if (note >= 0 && note < 128) {
        repaint(input.frame().keys[note].getSmallestIntegerContainer());
    }
}

void MidiKeyboard::apply(const CycleKeyboardInput::Change& change) {
    if (change.frameChanged) {
        const auto& frame = input.frame();
        scrollDown->setBounds(frame.scrollDown);
        scrollDown->setVisible(frame.canScrollDown);
        scrollUp->setBounds(frame.scrollUp);
        scrollUp->setVisible(frame.canScrollUp);
        repaint();
    } else if (change.repaintNotes.any()) {
        for (int note = 0; note < 128; ++note) {
            if (change.repaintNotes[size_t(note)]) {
                repaintNote(note);
            }
        }
    }

    if (change.feedbackNote.has_value()) {
        juce::String message = getText(*change.feedbackNote);
        if (*change.feedbackNote == input.auditionKey()) {
            message += " (audition key)";
        }
        showConsoleMsg(message);
    }
    if (change.sampleRetuneNote.has_value()) {
        getObj(SampleUtils).updateMidiNoteNumber(*change.sampleRetuneNote);
    }
}

void MidiKeyboard::forward(CycleKeyboardInput::Phase phase, const juce::MouseEvent& event) {
    apply(input.pointer(phase, { event.position, event.source.getIndex(), event.mods.isRightButtonDown() }));
}

void MidiKeyboard::mouseEnter(const juce::MouseEvent& event) {
    getObj(Console).setMouseUsage(true, true, false, true);
    getObj(Console).setKeys({});
    forward(CycleKeyboardInput::Phase::Enter, event);
}

void MidiKeyboard::mouseMove(const juce::MouseEvent& event) {
    forward(CycleKeyboardInput::Phase::Move, event);
}

void MidiKeyboard::mouseDown(const juce::MouseEvent& event) {
    forward(CycleKeyboardInput::Phase::Down, event);
}

void MidiKeyboard::mouseDrag(const juce::MouseEvent& event) {
    forward(CycleKeyboardInput::Phase::Drag, event);
}

void MidiKeyboard::mouseUp(const juce::MouseEvent& event) {
    forward(CycleKeyboardInput::Phase::Up, event);
}

void MidiKeyboard::mouseExit(const juce::MouseEvent& event) {
    forward(CycleKeyboardInput::Phase::Leave, event);
}

void MidiKeyboard::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) {
    apply(input.wheel(wheel.deltaX, wheel.deltaY));
}

void MidiKeyboard::focusLost(FocusChangeType) {
    apply(input.cancelPointers());
}

void MidiKeyboard::visibilityChanged() {
    if (!isShowing()) {
        apply(input.cancelPointers());
    }
}

void MidiKeyboard::parentHierarchyChanged() {
    if (!isShowing()) {
        apply(input.cancelPointers());
    }
}

void MidiKeyboard::handleNoteOn(juce::MidiKeyboardState*, int, int, float) {
    stateDirty.store(true);
}

void MidiKeyboard::handleNoteOff(juce::MidiKeyboardState*, int, int, float) {
    stateDirty.store(true);
}

void MidiKeyboard::timerCallback() {
    if (!stateDirty.exchange(false)) {
        return;
    }

    for (int note = 0; note < 128; ++note) {
        const bool down = keyboardState.isNoteOnForChannels(0xffff, note);
        if (drawnDown[size_t(note)] != down) {
            drawnDown.set(size_t(note), down);
            repaintNote(note);
        }
    }
}
