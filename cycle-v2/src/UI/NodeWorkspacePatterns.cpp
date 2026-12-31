#include "UI/NodeWorkspace.h"

namespace CycleV2 {

void NodeWorkspace::configurePatternLibrary(File factoryDirectory, File userDirectory) {
    patternLibrary = std::make_unique<PatternLibrary>(
            std::move(factoryDirectory), std::move(userDirectory));
    auto& picker = keyboard.patternPicker();
    picker.clear(dontSendNotification);
    const auto& records = patternLibrary->records();
    for (size_t index = 0; index < records.size(); ++index) {
        const auto& record = records[index];
        if (record.factory && !record.sequence.notes.empty()) {
            picker.addItem(record.name, (int) index + 1);
        }
    }
    picker.onChange = [this] {
        const int index = keyboard.patternPicker().getSelectedId() - 1;
        if (isPositiveAndBelow(index, (int) patternLibrary->records().size())) {
            keyboard.setSequence(patternLibrary->records()[(size_t) index].sequence);
        }
    };
    refreshAuditionPattern();
}

std::optional<PresetMidiSequence> NodeWorkspace::resolvedPresetSequence() const {
    if (patternLibrary != nullptr && canvas.presetPatternId().isNotEmpty()) {
        if (const auto* pattern = patternLibrary->find(canvas.presetPatternId())) {
            return pattern->sequence;
        }
    }
    return canvas.presetSequence();
}

void NodeWorkspace::refreshAuditionPattern() {
    auto& picker = keyboard.patternPicker();
    const auto* saved = patternLibrary ? patternLibrary->find(canvas.presetPatternId()) : nullptr;
    if (saved && saved->factory && !saved->sequence.notes.empty()) {
        const auto& records = patternLibrary->records();
        for (int item = 0; item < picker.getNumItems(); ++item) {
            if (&records[(size_t) picker.getItemId(item) - 1] == saved) {
                picker.setSelectedItemIndex(item, dontSendNotification);
                break;
            }
        }
    } else if (saved || canvas.presetSequence().has_value() || picker.getNumItems() == 0) {
        // Keep legacy preset phrases playable without listing them as factory choices.
        picker.setSelectedId(0, dontSendNotification);
        const auto phrase = resolvedPresetSequence();
        picker.setTextWhenNothingSelected(phrase ? "Preset phrase" : "No patterns");
        keyboard.setSequence(phrase);
        return;
    }
    if (picker.getSelectedId() == 0) {
        picker.setSelectedItemIndex(0, dontSendNotification);
    }
    picker.onChange();
}

}
