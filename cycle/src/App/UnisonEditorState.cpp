#include <cmath>

#include "UnisonEditorState.h"
#include "../Audio/Effects/Unison.h"

UnisonEditorState::UnisonEditorState(Unison& unison) :
        loadGeneration (unison.restorationGeneration())
    ,   unison         (unison) {
}

int UnisonEditorState::selectedVoice() const {
    if (loadGeneration != unison.restorationGeneration()) {
        return 0;
    }
    return juce::jlimit(0, voiceCount() - 1, selection);
}

void UnisonEditorState::reconcile() {
    selection = selectedVoice();
    loadGeneration = unison.restorationGeneration();
    if (!editing()) {
        edit = {};
    }
}

int UnisonEditorState::voiceCount() const {
    return unison.voiceCount();
}

bool UnisonEditorState::groupMode() const {
    return unison.isGroupMode();
}

double UnisonEditorState::parameterValue(int index) const {
    return unison.parameterValue(index, selectedVoice());
}

bool UnisonEditorState::selectVoice(int index) {
    reconcile();
    const int next = juce::jlimit(0, voiceCount() - 1, index);
    if (next == selection) {
        return false;
    }
    commitEdit();
    selection = next;
    projectSelection();
    return true;
}

void UnisonEditorState::projectSelection() {
    reconcile();
    unison.projectVoiceParameters(selection);
}

void UnisonEditorState::setMode(bool group) {
    commitEdit();
    unison.setMode(group, selectedVoice());
    reconcile();
}

bool UnisonEditorState::addVoice() {
    commitEdit();
    if (!unison.addVoice(Unison::UnivoiceData(0.5f, 0.5f, 0.f))) {
        return false;
    }
    selection = voiceCount() - 1;
    projectSelection();
    return true;
}

bool UnisonEditorState::removeVoice() {
    commitEdit();
    if (!unison.removeVoice(selectedVoice())) {
        return false;
    }
    projectSelection();
    return true;
}

bool UnisonEditorState::setParameter(int index, double value, bool further) {
    reconcile();
    return unison.setParameter(index, value, selection, further);
}

bool UnisonEditorState::beginEdit(int index) {
    reconcile();
    if (!juce::isPositiveAndBelow(index, Unison::numParams)) {
        return false;
    }
    commitEdit();
    edit = { index, selection, groupMode(), loadGeneration, parameterValue(index) };
    return true;
}

bool UnisonEditorState::updateEdit(double value) {
    reconcile();
    if (!editing() || !std::isfinite(value)) {
        return false;
    }
    value = juce::jlimit(0.0, 1.0, value);
    const double previous = parameterValue(edit.index);
    if (previous == value) {
        return false;
    }
    const auto revision = unison.revision();
    (void) setParameter(edit.index, value);
    return unison.revision() != revision && parameterValue(edit.index) != previous;
}

bool UnisonEditorState::commitEdit() {
    reconcile();
    const bool changed = editing() && parameterValue(edit.index) != edit.before;
    edit = {};
    return changed;
}

bool UnisonEditorState::cancelEdit() {
    reconcile();
    if (!editing()) {
        return false;
    }
    const auto cancelled = edit;
    edit = {};
    if (parameterValue(cancelled.index) == cancelled.before) {
        return false;
    }
    const auto revision = unison.revision();
    (void) setParameter(cancelled.index, cancelled.before);
    return unison.revision() != revision;
}

bool UnisonEditorState::editing() const {
    return edit.index >= 0 && edit.generation == unison.restorationGeneration()
            && edit.voice == selectedVoice() && edit.group == groupMode();
}
