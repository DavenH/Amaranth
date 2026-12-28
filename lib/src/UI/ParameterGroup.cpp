#include "ParameterGroup.h"

#include <Definitions.h>
#include <UI/Presentation/ParameterUpdatePolicy.h>


#include "../App/EditWatcher.h"
#include "../App/Settings.h"
#include "../App/SingletonRepo.h"
#include "../Inter/UndoableActions.h"
#include "../Util/ScopedBooleanSwitcher.h"

namespace {
    String describeSlider(Slider* slider) {
        if (slider == nullptr) {
            return "null";
        }

        String name = slider->getName();
        return name.isEmpty() ? "unnamed" : name;
    }
}

ParameterGroup::ParameterGroup(SingletonRepo* repo, const String& name, Worker* worker) :
        SingletonAccessor   (repo, name)
    ,   worker              (worker)
    ,   updatingAllSliders  (false)
    ,   knobUIUpdater       (this)
    ,   sliderStartingValue (0.5)
{
}

bool ParameterGroup::paramTriggersAggregateUpdate(int knobIndex) {
    return !updatingAllSliders || (updatingAllSliders && knobIndex == knobs.size() - 1);
}

/*
 * User-interface source
 */
void ParameterGroup::sliderValueChanged(Slider* slider) {
    int knobIndex = knobs.indexOf(slider);
    if(knobIndex < 0) {
        return;
    }

    knobUIUpdater.knobValues[knobIndex] = slider->getValue();

    bool aggregateUpdate = paramTriggersAggregateUpdate(knobIndex);
    DBG("ParameterGroup::sliderValueChanged"
        + String(" group=") + getName()
        + " knob=" + String(knobIndex)
        + " slider=" + describeSlider(slider)
        + " value=" + String(slider->getValue(), 6)
        + " aggregate=" + String(aggregateUpdate ? 1 : 0)
        + " realtime=" + String(getSetting(UpdateGfxRealtime) ? 1 : 0));

    bool didAnythingSignificant = worker->updateDsp(knobIndex, slider->getValue(), aggregateUpdate);
    bool globalUpdate = worker->shouldTriggerGlobalUpdate(slider);
    bool localUpdate  = worker->shouldTriggerLocalUpdate(slider);

    DBG("ParameterGroup::sliderValueChanged result"
        + String(" group=") + getName()
        + " knob=" + String(knobIndex)
        + " changed=" + String(didAnythingSignificant ? 1 : 0)
        + " global=" + String(globalUpdate ? 1 : 0)
        + " local=" + String(localUpdate ? 1 : 0));

    if(didAnythingSignificant) {
        if (ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Live,
                globalUpdate, getSetting(UpdateGfxRealtime) != 0)) {
            DBG("ParameterGroup::sliderValueChanged triggerRefreshUpdate group=" + getName());
            triggerRefreshUpdate();
        }

        else if(localUpdate) {
            DBG("ParameterGroup::sliderValueChanged doLocalUIUpdate group=" + getName());
            worker->doLocalUIUpdate();
        }
    }
}

void ParameterGroup::sliderDragStarted(Slider* slider) {
    sliderStartingValue = slider->getValue();
    bool globalUpdate = worker->shouldTriggerGlobalUpdate(slider);

    DBG("ParameterGroup::sliderDragStarted"
        + String(" group=") + getName()
        + " slider=" + describeSlider(slider)
        + " value=" + String(sliderStartingValue, 6)
        + " global=" + String(globalUpdate ? 1 : 0)
        + " realtime=" + String(getSetting(UpdateGfxRealtime) ? 1 : 0));

    if (ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Begin,
            globalUpdate, getSetting(UpdateGfxRealtime) != 0)) {
        triggerReduceUpdate();
    }
}

void ParameterGroup::sliderDragEnded(Slider* slider) {
    auto* action = new SliderValueChangedAction(repo, worker->getUpdateSource(),
                                                slider, sliderStartingValue);
    getObj(EditWatcher).addAction(action, true);

    bool globalUpdate = worker->shouldTriggerGlobalUpdate(slider);
    DBG("ParameterGroup::sliderDragEnded"
        + String(" group=") + getName()
        + " slider=" + describeSlider(slider)
        + " start=" + String(sliderStartingValue, 6)
        + " end=" + String(slider->getValue(), 6)
        + " global=" + String(globalUpdate ? 1 : 0));

    if (ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Finish, globalUpdate, true)) {
        triggerRestoreUpdate();
    }
}

void ParameterGroup::doGlobalUIUpdate(bool force) {
    DBG("ParameterGroup::doGlobalUIUpdate"
        + String(" group=") + getName()
        + " force=" + String(force ? 1 : 0));

    worker->doGlobalUIUpdate(force);
}

void ParameterGroup::reduceDetail() {
    DBG("ParameterGroup::reduceDetail group=" + getName());
    worker->reduceDetail();
}

void ParameterGroup::restoreDetail() {
    DBG("ParameterGroup::restoreDetail group=" + getName());
    worker->restoreDetail();
}

/*
 * Automation or persistence source
 */
void ParameterGroup::setKnobValue(int knobIndex, double knobValue,
                                  bool doGlobalUIUpdate, bool isAutomation) {
    jassert(knobIndex < knobs.size());

    bool aggregateUpdate = paramTriggersAggregateUpdate(knobIndex);
    DBG("ParameterGroup::setKnobValue"
        + String(" group=") + getName()
        + " knob=" + String(knobIndex)
        + " value=" + String(knobValue, 6)
        + " aggregate=" + String(aggregateUpdate ? 1 : 0)
        + " doGlobal=" + String(doGlobalUIUpdate ? 1 : 0)
        + " automation=" + String(isAutomation ? 1 : 0));

    bool didAnythingSignificant = worker->updateDsp(knobIndex, knobValue, aggregateUpdate);
    setKnobDisplayValue(knobIndex, knobValue, isAutomation);

    bool globalUpdate = worker->shouldTriggerGlobalUpdate(knobs[knobIndex]);
    DBG("ParameterGroup::setKnobValue result"
        + String(" group=") + getName()
        + " knob=" + String(knobIndex)
        + " changed=" + String(didAnythingSignificant ? 1 : 0)
        + " global=" + String(globalUpdate ? 1 : 0));

    if(doGlobalUIUpdate && didAnythingSignificant && globalUpdate) {
        DBG("ParameterGroup::setKnobValue triggerRefreshUpdate group=" + getName());
        triggerRefreshUpdate();
    }
}

void ParameterGroup::setKnobDisplayValue(int knobIndex, double knobValue, bool isAutomation) {
    jassert(knobIndex < knobs.size());
    knobUIUpdater.setKnobUpdate(knobIndex, knobValue);

    if (isAutomation) {
        knobUIUpdater.triggerAsyncUpdate();
    } else {
        knobs[knobIndex]->setValue(knobValue, dontSendNotification);
    }
}

double ParameterGroup::getKnobValue(int knobIdx) const {
    return valueSource != nullptr ? valueSource->parameterValue(knobIdx) : knobUIUpdater.knobValues[knobIdx];
}

bool ParameterGroup::readKnobXML(const XmlElement* effectElem) {
    ScopedBooleanSwitcher restoring(updatingAllSliders);
    return ParameterValueCodec::readXML(*effectElem, *this);
}

void ParameterGroup::writeKnobXML(XmlElement* effectElem) const {
    ParameterValueCodec::writeXML(*effectElem, *this);
}

bool ParameterGroup::readKnobJSON(const var& json) {
    ScopedBooleanSwitcher restoring(updatingAllSliders);
    return ParameterValueCodec::readJSON(json, *this);
}

var ParameterGroup::writeKnobJSON() const {
    return ParameterValueCodec::writeJSON(*this);
}

void ParameterGroup::setValueSource(const ParameterValueCodec::Values& source) {
    jassert(source.parameterCount() == knobs.size());
    valueSource = &source;
}

int ParameterGroup::parameterCount() const {
    return knobs.size();
}

double ParameterGroup::parameterValue(int index) const {
    return valueSource != nullptr ? valueSource->parameterValue(index) : knobs[index]->getValue();
}

void ParameterGroup::restoreParameter(int index, double value) {
    worker->overrideValueOptionally(index, value);
    setKnobValue(index, value, false);
}

void ParameterGroup::finishedRestoringParameters() {
    worker->finishedUpdatingAllSliders();
}

void ParameterGroup::listenToKnobs() {
    for(int i = 0; i < knobs.size(); ++i) {
        Slider* knob = knobs.getUnchecked(i);
        knob->addListener(this);
        knob->setRange(0, 1);
        knobUIUpdater.knobValues[i] = knob->getValue();
    }
}

void ParameterGroup::addKnobsTo(Component* component) {
    for(auto slider : knobs) {
        component->addAndMakeVisible(slider);
    }
}

ParameterGroup::Worker::Worker(SingletonRepo* repo, const String& name) :
    paramGroup(new ParameterGroup(repo, name, this)) {
}
