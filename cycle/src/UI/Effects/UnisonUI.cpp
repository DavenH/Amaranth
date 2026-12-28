#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Design/Updating/Updater.h>
#include <UI/Widgets/Knob.h>
#include <Util/Util.h>

#include "UnisonUI.h"

#include "../../App/CycleTour.h"
#include "../../Audio/Effects/Unison.h"
#include "../../Util/CycleEnums.h"
#include "../CycleDefs.h"
#include "../Presentation/UnisonPresentation.h"

UnisonUI::UnisonUI(SingletonRepo* repo, Effect* effect) :
        GuilessEffect       ("UnisonUI", "Unison", Unison::numParams, repo, effect,
                             EffectTypes::TypeUnison, UpdateSources::SourceUnison)
    ,   unison              (dynamic_cast<Unison*>(effect))
    ,   editorState         (*unison)
    ,   selectedVoiceValues (*this)
    ,   voiceSelector       (repo, this)
    ,   addRemover          (this, repo, "Unison voice") {
    const int maxOrder = getConstant(MaxUnisonOrder);
    const int maxDetune = getConstant(MaxDetune);
    for (int index = 0; index < Unison::numParams; ++index) {
        const auto spec = UnisonPresentation::knob(index, getWidth(), maxOrder, maxDetune);
        auto* control = new Knob(repo, index, spec.hint, Unison::resetValue(index));
        control->setStringFunctions(spec.display, spec.console);
        paramGroup->addSlider(control);
    }
    minTitleSize = UnisonPresentation::minTitleSize;

    modeBox.addItem("Group", Group);
    modeBox.addItem("Single", Single);
    modeBox.setSelectedId(Group, dontSendNotification);
    modeBox.setColour(ComboBox::outlineColourId, Colours::black);
    modeBox.addListener(this);
    modeBox.setWantsKeyboardFocus(false);
    addAndMakeVisible(&modeBox);
    addAndMakeVisible(&voiceSelector);
    addAndMakeVisible(&addRemover);
    voiceSelector.setVisible(false);
    addRemover.setVisible(false);
    voiceSelector.setItemName("Unison voice");
}

void UnisonUI::init() {
    jassert(unison != nullptr);
    GuilessEffect::init();
    paramGroup->setValueSource(selectedVoiceValues);
    refreshParameterDisplays();
    documentSubscription.reset();
    documentSubscription = getObj(CycleEffectsDocument).subscribe(*this);
}

void UnisonUI::effectRestored(
        const Effect* effect, CycleEffectsDocument::Format format, bool accepted) {
    if (effect == unison && (format == CycleEffectsDocument::Format::XML || accepted)) {
        refreshParameterDisplays();
    }
}

String UnisonUI::getKnobName(int index) const {
    return UnisonPresentation::knob(index, getWidth(), getConstant(MaxUnisonOrder), getConstant(MaxDetune)).caption;
}

bool UnisonUI::isEffectEnabled() const {
    return unison->isEnabled();
}

void UnisonUI::setEffectEnabled(bool value, bool sendUIUpdate, bool sendDspUpdate) {
    if (unison->setEnabled(value, sendDspUpdate) && sendUIUpdate) {
        GuilessEffect::effectEnablementChanged(sendUIUpdate, sendDspUpdate);
    }
    enableButton.setHighlit(isEffectEnabled());
}

bool UnisonUI::updateDsp(int index, double value, bool doFurtherUpdate) {
    return editorState.setParameter(index, value, doFurtherUpdate);
}

void UnisonUI::reconcileLoadedState(bool sendUIUpdate) {
    editorState.reconcile();
    unison->reconcileLoadedState();
    refreshParameterDisplays();
    if (sendUIUpdate && isEffectEnabled()) {
        paramGroup->forceNextUIUpdate = true;
        paramGroup->triggerRefreshUpdate();
    }
}

void UnisonUI::comboBoxChanged(ComboBox* box) {
    if (box == &modeBox) {
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);
        modeChanged(true, true);
    }
}

void UnisonUI::modeChanged(bool updateAudio, bool graphicUpdate) {
    if (updateAudio) {
        editorState.setMode(modeBox.getSelectedId() == Group);
    }
    refreshParameterDisplays();
    if (graphicUpdate) {
        doUpdate(SourceUnison);
    }
}

void UnisonUI::refreshModeDisplay() {
    const bool group = isGroupMode();
    addRemover.setVisible(!group);
    voiceSelector.setVisible(!group);
    const auto applicable = getApplicableKnobs();
    for (int index = 0; index < Unison::numParams; ++index) {
        paramGroup->getKnob<Slider>(index)->setVisible(applicable.contains(index));
    }
    paramGroup->getKnob<Knob>(Unison::Width)->setColour(UnisonPresentation::widthColour(group));
    resized();
    repaint();
}

int UnisonUI::getCurrentIndex() {
    editorState.reconcile();
    voiceSelector.currentIndex = editorState.selectedVoice();
    return voiceSelector.currentIndex;
}

int UnisonUI::SelectedVoiceValues::parameterCount() const {
    return Unison::numParams;
}

double UnisonUI::SelectedVoiceValues::parameterValue(int index) const {
    panel.getCurrentIndex();
    return panel.editorState.parameterValue(index);
}

void UnisonUI::refreshParameterDisplays() {
    getCurrentIndex();
    modeBox.setSelectedId(isGroupMode() ? Group : Single, dontSendNotification);
    for (int index = 0; index < Unison::numParams; ++index) {
        paramGroup->setKnobDisplayValue(index, selectedVoiceValues.parameterValue(index));
    }
    enableButton.setHighlit(isEffectEnabled());
    refreshModeDisplay();
}

void UnisonUI::buttonClicked(Button* button) {
    if (button == &enableButton) {
        GuilessEffect::buttonClicked(button);
        return;
    }
    bool changed = false;
    if (button == &addRemover.add) {
        changed = editorState.addVoice();
    } else if (button == &addRemover.remove) {
        changed = editorState.removeVoice();
    }
    if (changed) {
        getCurrentIndex();
        refreshSelectedVoiceDisplays();
        if (isEffectEnabled()) {
            paramGroup->triggerRefreshUpdate();
        }
    }
    getObj(EditWatcher).setHaveEditedWithoutUndo(true);
    voiceSelector.repaint();
}

void UnisonUI::setExtraTitleElements(Rectangle<int>& right) {
    modeBox.setBounds(UnisonPresentation::modeBounds(right));
}

void UnisonUI::setExtraRightElements(Rectangle<int>& r) {
    const auto layout = UnisonPresentation::extraRight(r, isGroupMode());
    r = layout.remaining;
    if (!isGroupMode()) {
        addRemover.setBounds(layout.addRemove);
        voiceSelector.setBounds(layout.selector);
    }
}

int UnisonUI::VoiceSelector::getSize() {
    panel->editorState.reconcile();
    return panel->editorState.voiceCount();
}

int UnisonUI::VoiceSelector::getCurrentIndexExternal() {
    return panel->getCurrentIndex();
}

void UnisonUI::VoiceSelector::selectionChanged() {
    if (!panel->editorState.selectVoice(currentIndex)) {
        panel->editorState.projectSelection();
    }
    currentIndex = panel->editorState.selectedVoice();
    panel->refreshSelectedVoiceDisplays();
}

void UnisonUI::refreshSelectedVoiceDisplays() {
    for (int index : { Unison::Pan, Unison::Phase, Unison::Fine }) {
        paramGroup->setKnobDisplayValue(index, selectedVoiceValues.parameterValue(index));
    }
}

void UnisonUI::VoiceSelector::rowClicked(int row) {
    // SelectorPanel preassigns its public event index for wheel/menu events.
    if (Util::assignAndWereDifferent(currentIndex, row)) {
        selectionChanged();
    }
}

void UnisonUI::updateSelection() {
    voiceSelector.selectionChanged();
}

bool UnisonUI::isGroupMode() const {
    return editorState.groupMode();
}

void UnisonUI::writeXML(XmlElement* registry) const {
    unison->writeXML(registry);
}

bool UnisonUI::readXML(const XmlElement* registry) {
    const bool accepted = unison->readXML(registry);
    effectRestored(unison, CycleEffectsDocument::Format::XML, accepted);
    return accepted;
}

var UnisonUI::writeJSON() const {
    return unison->writeJSON();
}

bool UnisonUI::readJSON(const var& object) {
    const bool accepted = unison->readJSON(object);
    effectRestored(unison, CycleEffectsDocument::Format::JSON, accepted);
    return accepted;
}

Array<Rectangle<int>> UnisonUI::getOutlinableRects() {
    Array<Rectangle<int>> rectangles;
    if (!isGroupMode()) {
        rectangles.add(voiceSelector.getBounds());
        rectangles.add(addRemover.getBounds());
    }
    return rectangles;
}

Array<int> UnisonUI::getApplicableKnobs() {
    Array<int> parameters;
    for (int index : UnisonPresentation::parameterIds(isGroupMode())) {
        parameters.add(index);
    }
    return parameters;
}

juce::Component* UnisonUI::getComponent(int which) {
    if (which <= Unison::Fine) {
        return paramGroup->getKnob<Slider>(which);
    }
    switch (which) {
        case CycleTour::TargUniVoiceSlct:     return &voiceSelector;
        case CycleTour::TargUniMode:          return &modeBox;
        case CycleTour::TargUniAddRemove:     return &addRemover;
        case CycleTour::TargLayerAddButton:   return &addRemover.add;
        case CycleTour::TargLayerRemoveButton: return &addRemover.remove;
        default: return nullptr;
    }
}

void UnisonUI::triggerModeChanged(bool group) {
    modeBox.setSelectedId(group ? Group : Single);
}
