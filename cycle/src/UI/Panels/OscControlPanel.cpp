#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Design/Updating/Updater.h>

#include <App/CycleTour.h>

#include "OscControlPanel.h"
#include "../CycleGraphicsUtils.h"
#include "../Presentation/OscillatorPanelPresentation.h"
#include "../Widgets/HSlider.h"
#include "../../Audio/Effects/Unison.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Util/CycleEnums.h"
#include "../CycleDefs.h"

OscControlPanel::OscControlPanel(SingletonRepo* repo) :
        SingletonAccessor (repo, "OscControlPanel")
    ,   Worker            (repo, "OscControlPanel") {
    oscillatorDocument = &getObj(CycleOscillatorDocument);
}

OscControlPanel::~OscControlPanel() {
    // ParameterGroup's pending updater must release its value source before the subscription dies.
    paramGroup.reset();
}

void OscControlPanel::init() {
    synth = &getObj(SynthAudioSource);
    oscillatorDocument = &getObj(CycleOscillatorDocument);

    paramGroup->addSlider(volume = new HSlider(repo, "VOLUME", OscillatorPanelPresentation::message(Volume), false));
    paramGroup->addSlider(octave = new HSlider(repo, "OCTAVE", OscillatorPanelPresentation::message(Octave), false));
    paramGroup->addSlider(speed  = new HSlider(repo, "DURATION", OscillatorPanelPresentation::message(Speed), false));

    paramGroup->listenToKnobs();
    subscription = oscillatorDocument->subscribe(*this);
    paramGroup->setValueSource(*subscription);
    oscillatorChanged((1u << numSliders) - 1, CycleOscillatorDocument::DisplayDelivery::Immediate);

    hSliders[Volume] = volume;
    hSliders[Octave] = octave;
    hSliders[Speed]  = speed;

    for (int index = 0; index < numSliders; ++index) {
        hSliders[index]->setStringFunctions(OscillatorPanelPresentation::valueFormat(index),
                                           OscillatorPanelPresentation::consoleFormat(index));
    }

    addAndMakeVisible(volume);
    addAndMakeVisible(octave);
    addAndMakeVisible(speed);

    startTimer(100);
}

void OscControlPanel::paint(Graphics& g) {
    getObj(CycleGraphicsUtils).fillBlackground(this, g);
}

bool OscControlPanel::doUpdateWithSpeedSlider() {
    return getSetting(ViewStage) >= ViewStages::PostEnvelopes &&
           (synth->getUnison().isEnabled() || getObj(MeshLibrary).getCurrentProps(LayerGroups::GroupPitch)->active);
}

bool OscControlPanel::shouldTriggerGlobalUpdate(Slider* slider) {
    if (slider == octave || (slider == speed && !doUpdateWithSpeedSlider())) {
        return false;
    }

    return true;
}

void OscControlPanel::sliderValueChanged(Slider* slider) {
    if (slider == speed) {
        getObj(SynthAudioSource).updateTempoScale();
    }

    paramGroup->sliderValueChanged(slider);
}

void OscControlPanel::restoreDetail() {
    getObj(Updater).update(UpdateSources::SourceOscCtrls, RestoreDetail);
}

void OscControlPanel::reduceDetail() {
    getObj(Updater).update(UpdateSources::SourceOscCtrls, ReduceDetail);
}

void OscControlPanel::doGlobalUIUpdate(bool force) {
    getObj(Updater).update(UpdateSources::SourceOscCtrls);
}

bool OscControlPanel::updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) {
    auto* owner = oscillatorDocument.get();
    return owner != nullptr && owner->setParameter(
            knobIndex, knobValue, CycleOscillatorDocument::DisplayDelivery::Queued, subscription.get());
}

void OscControlPanel::oscillatorChanged(
        unsigned touched, CycleOscillatorDocument::DisplayDelivery delivery) {
    for (int index = 0; index < numSliders; ++index) {
        if ((touched & (1u << index)) != 0) {
            paramGroup->setKnobDisplayValue(index, subscription->parameterValue(index),
                    delivery == CycleOscillatorDocument::DisplayDelivery::Queued);
        }
    }
}

void OscControlPanel::resized() {
    const auto geometry = OscillatorPanelPresentation::layout(getWidth(), getHeight());
    for (int i = 0; i < numSliders; ++i) {
        hSliders[i]->setBounds(geometry.sliders[i]);
    }
}

void OscControlPanel::writeXML(XmlElement* element) const {
    if (auto* owner = oscillatorDocument.get()) {
        owner->writeXML(element);
    }
}

bool OscControlPanel::readXML(const XmlElement* element) {
    auto* owner = oscillatorDocument.get();
    return owner != nullptr && owner->readXML(element);
}

var OscControlPanel::writeJSON() const {
    auto* owner = oscillatorDocument.get();
    return owner != nullptr ? owner->writeJSON() : var();
}

bool OscControlPanel::readJSON(const var& object) {
    auto* owner = oscillatorDocument.get();
    return owner != nullptr && owner->readJSON(object);
}

void OscControlPanel::setLengthInSeconds(float value) {
    if (auto* owner = oscillatorDocument.get()) {
        owner->setLengthInSeconds(value);
    }
}

float OscControlPanel::getVolumeScale() {
    return synth->getOutputGain();
}

float OscControlPanel::getLengthInSeconds() const {
    return synth->getVoiceLengthSeconds();
}

void OscControlPanel::timerCallback() {
    volume->setCurrentValue(synth->getLastAudioLevel());
}

juce::Component* OscControlPanel::getComponent(int which) {
    switch (which) {
        case CycleTour::TargMasterVol: return volume;
        case CycleTour::TargMasterOct: return octave;
        case CycleTour::TargMasterLen: return speed;
        default:
            break;
    }

    return nullptr;
}
