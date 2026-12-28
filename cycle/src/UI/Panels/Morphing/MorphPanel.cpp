#include <utility>

#include <App/AppConstants.h>
#include <App/Doc/PresetJson.h>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/ModulationService.h>
#include <Audio/Multisample.h>
#include <Curve/Mesh/VertCube.h>
#include <Definitions.h>
#include <Design/Updating/Updater.h>
#include <Inter/Interactor.h>
#include <UI/Widgets/CalloutUtils.h>
#include <UI/Widgets/IconButton.h>
#include <Util/Arithmetic.h>

#include "CubeDisplay.h"
#include "MorphPanel.h"
#include "../../Presentation/MorphPanelPresentation.h"
#include "../../Presentation/MorphSliderUpdatePolicy.h"

#include "../CycleDefs.h"
#include "../GeneralControls.h"
#include "../MainPanel.h"
#include "../PlaybackPanel.h"
#include "../VertexPropertiesPanel.h"
#include "../../CycleGraphicsUtils.h"
#include "../../Widgets/HSlider.h"
#include "../../Widgets/MorphSlider.h"
#include "../../Widgets/MidiKeyboard.h"
#include "../../../App/CycleTour.h"
#include "../../VisualDsp.h"

// Publication is independent of the initiating view's lifetime and always outside Slider's setter.
class MorphPanel::ControlPublication final : public CycleMorphDocument::PublicationScheduler {
public:
    explicit ControlPublication(MorphPanel& panel) : origin(&panel) {
    }

    void post(CycleMorphDocument::Publication publication) override {
        juce::MessageManager::callAsync([origin = origin, publication = std::move(publication)] {
            if (origin != nullptr) {
                origin->updateCube();
            }
            publication.deliver();
        });
    }

private:
    juce::Component::SafePointer<MorphPanel> origin;
};

// A projection-local value source accepts intent synchronously even when Slider listeners are queued.
// Display-only float roundtrips never become authored values or sparse-restore fallbacks.
class MorphPanel::ControlValue final : public juce::Value::ValueSource {
public:
    ControlValue(CycleMorphDocument& owner, CycleMorphDocument::Subscription& origin, int index) :
            owner  (&owner)
        ,   origin (&origin)
        ,   index  (index)
        ,   value  (index == 3 ? owner.pan() : owner.commandValue(dimension()))
        ,   projectedGeneration (owner.snapshot().generation) {
    }

    juce::var getValue() const override { return value; }

    void setValue(const juce::var& next) override {
        value = double(next);
        if (auto* document = owner.get()) {
            document->acceptControlValue(dimension(), value, origin);
            projectedGeneration = document->snapshot().generation;
        }
        sendChangeMessage(false);
    }

    bool precedes(std::uint64_t generation) const { return projectedGeneration < generation; }

    void display(double next, std::uint64_t generation) {
        value = next;
        projectedGeneration = generation;
        sendChangeMessage(true);
    }

    void detach() {
        owner = nullptr;
        origin = nullptr;
    }

private:
    int dimension() const {
        constexpr int dimensions[] { Vertex::Time, Vertex::Red, Vertex::Blue };
        return index == 3 ? CycleMorphDocument::panDimension : dimensions[index];
    }

    juce::WeakReference<CycleMorphDocument> owner;
    CycleMorphDocument::Subscription* origin;
    int index;
    double value;
    std::uint64_t projectedGeneration;
};

MorphPanel::MorphPanel(SingletonRepo* repo) :
        SingletonAccessor(repo, "MorphPanel")
    ,	primeYllw(	1, 1, this, repo, "Set time range as primary axis", "1")
    ,	primeRed(	0, 1, this, repo, "Set key scale range as primary axis", "2")
    ,	primeBlue(	2, 1, this, repo, "Set modulation range as primary axis", "3")
    ,	linkYllw(	1, 1, this, repo, "Move the ends of selected vert's time range in unison", "t, 7")
    ,	linkRed(	0, 1, this, repo, "Move the ends of selected vert's red range in unison", "k, 8")
    ,	linkBlue(	2, 1, this, repo, "Move the ends of selected vert's blue range in unison", "m, 9")
    ,	rangeYllw(	1, 1, this, repo, "Use slider's position & depth for time-span of new vertex cubes")
    ,	rangeRed(	0, 1, this, repo, "Use slider's position & depth for red-range span of new vertex cubes")
    ,	rangeBlue(	2, 1, this, repo, "Use slider's position & depth for blue-range span of new vertex cubes")
    ,	yllwSlider(	repo, "TIME", MorphPanelPresentation::message(0), true)
    ,	redSlider(	repo, "Red", MorphPanelPresentation::message(1), true)
    ,	blueSlider(	repo, "Blue", MorphPanelPresentation::message(2), true)
    ,	panSlider(	repo, "PAN", MorphPanelPresentation::message(3), true) {
    morphDocument = &getObj(CycleMorphDocument);
}

MorphPanel::~MorphPanel() {
    stopTimer();
    for (auto* slider : { &yllwSlider, &redSlider, &blueSlider }) {
        slider->removeListener(this);
    }
    panSlider.removeListener(this);
    for (auto& value : controlValues) {
        if (value != nullptr) {
            value->detach();
        }
    }
    subscription.reset();
}

void MorphPanel::timerCallback() {
    const auto feedback = getObj(ModulationService).feedback();
    if (feedback.red.generation != redFeedbackGeneration) {
        redFeedbackGeneration = feedback.red.generation;
        redDimUpdated(feedback.red.value);
    }
    if (feedback.blue.generation != blueFeedbackGeneration) {
        blueFeedbackGeneration = feedback.blue.generation;
        blueDimUpdated(feedback.blue.value);
    }
}

void MorphPanel::init() {
    yllwSlider.dim = Vertex::Time;
    redSlider.dim  = Vertex::Red;
    blueSlider.dim = Vertex::Blue;

    cubeDisplay = std::make_unique<CubeDisplay>(repo);
    addAndMakeVisible(cubeDisplay.get());

//	cube = PNGImageFormat().loadFrom(CycleImages::cube_png, CycleImages::cube_pngSize);

    HSlider* sliders[] = { &blueSlider, &redSlider, &yllwSlider, &panSlider };

    Colour yellow = Color(1.f, 0.8f, 0.27f).toColour();

    for (auto & slider : sliders) {
        slider->addListener(this);
        slider->setRange(0, 1);
        slider->setValue(0, dontSendNotification);
        slider->setColour(yellow);

        addAndMakeVisible(slider);
    }

    HSlider* formattedSliders[] { &yllwSlider, &redSlider, &blueSlider, &panSlider };
    for (int index = 0; index < 4; ++index) {
        formattedSliders[index]->setStringFunction(MorphPanelPresentation::valueFormat(index));
    }

    publications = std::make_unique<ControlPublication>(*this);
    subscription = morphDocument->subscribe(*this, publications.get());
    Slider* controls[] { &yllwSlider, &redSlider, &blueSlider, &panSlider };
    for (int index = 0; index < 4; ++index) {
        controlValues[static_cast<size_t>(index)] = new ControlValue(*morphDocument, *subscription, index);
        juce::Value value(controlValues[static_cast<size_t>(index)].get());
        controls[index]->getValueObject().referTo(value);
    }
    panSlider.setColour(Colour::greyLevel(0.8f));

    addAndMakeVisible(&slidersArea);

    Component* rangeTemp[] = { &rangeYllw, &rangeRed, &rangeBlue };
    CalloutUtils::addRetractableCallout(rangeCO, rangePO, repo, 0, 1, rangeTemp,
                                        numElementsInArray(rangeTemp), this, true);

    Component* dimTemp[] = { &primeYllw, &primeRed, &primeBlue };
    CalloutUtils::addRetractableCallout(dimCO, dimPO, repo, 0, 1, dimTemp,
                                        numElementsInArray(dimTemp), this, true);

    Component* linkTemp[] = { &linkYllw, &linkRed, &linkBlue };
    CalloutUtils::addRetractableCallout(linkCO, linkPO, repo, 0, 1, linkTemp,
                                        numElementsInArray(linkTemp), this, true);

    setWantsKeyboardFocus(false);

    updateHighlights();
    startTimerHz(60);
}

void MorphPanel::setDepth(int dim, float depth) {
    morphDocument->setDepth(dim, depth, inputOrigin());
    repaintDepths();
}

void MorphPanel::paint(Graphics& g) {
    getObj(CycleGraphicsUtils).fillBlackground(this, g);

    const auto layout = MorphPanelPresentation::layout(getWidth(), getHeight());
    const auto& backdrop = layout.backdrop;
    g.setGradientFill(ColourGradient(backdrop.inner, backdrop.centre, backdrop.outer, backdrop.edge, true));
    g.fillRect(backdrop.bounds);

    const String positionStr("morph Position");
    const auto& silkscreen = *getObj(MiscGraphics).getSilkscreen();
    const auto position = layout.positionTitle.baseline(Util::getStringWidth(silkscreen, positionStr));
    getObj(MiscGraphics).drawShadowedText(g, positionStr, position.x, position.y, silkscreen);

    for (const auto& rule : layout.rules) {
        g.setColour(rule.fill);
        g.fillRect(rule.bounds);
        g.setColour(rule.outline);
        g.drawRect(rule.bounds);
    }

    const String titles[] { "x axis", "cube range", "link" };
    for (int i : { 0, 2, 1 }) {
        const auto baseline = layout.calloutTitles[i].baseline(roundToInt(Util::getStringWidth(silkscreen, titles[i])));
        getObj(MiscGraphics).drawShadowedText(g, titles[i], baseline.x, baseline.y, silkscreen);
    }
}

float MorphPanel::getValue(int index) { return morphDocument->getValue(index); }
float MorphPanel::getYellow() { return morphDocument->getYellow(); }
float MorphPanel::getRed() { return morphDocument->getRed(); }
float MorphPanel::getBlue() { return morphDocument->getBlue(); }

MorphPosition MorphPanel::getMorphPosition() {
    return morphDocument->getMorphPosition();
}

MorphPosition MorphPanel::getOffsetPosition(bool includingDepths) {
    return morphDocument->getOffsetPosition(includingDepths);
}

void MorphPanel::resized() {
    const auto layout = MorphPanelPresentation::layout(getWidth(), getHeight());
    cubeBounds = layout.cube;
    cubeDisplay->setBounds(cubeBounds);

    Slider* sliders[] { &yllwSlider, &redSlider, &blueSlider, &panSlider };
    for (int i = 0; i < 4; ++i) {
        sliders[i]->setBounds(layout.sliders[i]);
    }
    dimCO->setBounds(layout.callouts[0]);
    rangeCO->setBounds(layout.callouts[1]);
    linkCO->setBounds(layout.callouts[2]);
    slidersArea.setBounds(layout.slidersArea);
    slidersArea.toBack();
}

void MorphPanel::sliderValueChanged(Slider* slider) {
    if (morphDocument == nullptr) {
        return;
    }
    if (slider == &panSlider) {
        if (CycleMorphDocument::requiresGraphicGridRefresh(CycleMorphDocument::panDimension,
                getSetting(CurrentMorphAxis), getSetting(ViewStage))) {
            triggerRefreshUpdate();
        }

        return;
    }

    auto* mslider = dynamic_cast<MorphSlider*>(slider);

    if(mslider != nullptr) {
        applyLivePosition(mslider->dim, morphDocument->getValue(mslider->dim), true);
    }
}

void MorphPanel::updateModPosition(int dim, float value) {
    applyLivePosition(dim, value, false);
}

void MorphPanel::applyLivePosition(int dim, float value, bool fromControl) {
    std::optional<CycleMorphDocument::Snapshot> completed;
    if (fromControl) {
        completed = morphDocument->completeControlValue(dim, inputOrigin());
        if (!completed) {
            return;
        }
        value = float(completed->value(dim));
    }

    if (dim == Vertex::Red) {
        DBG("MorphPanel::updateModPosition red=" + String(value));
    }

    if (dim == Vertex::Red) {
        getObj(MidiKeyboard).setAuditionKey(getCurrentMidiKey());
    }

    cubeDisplay->triggerAsyncUpdate();

    if (fromControl) {
        // Preserve the old displayed float roundtrip without overwriting accepted double intent.
        const int index = dim == Vertex::Time ? 0 : dim == Vertex::Red ? 1 : 2;
        controlValues.at(static_cast<size_t>(index))->display(value, completed->generation);
    } else {
        setValue(dim, value);
    }

    if (CycleMorphDocument::requiresGraphicGridRefresh(dim, getSetting(CurrentMorphAxis), getSetting(ViewStage))) {
        if (!getSetting(DrawWave)) {
            triggerRefreshUpdate();
        } else {
            auto& multi = getObj(Multisample);
            PitchedSample* existing = multi.getCurrentSample();

            multi.performUpdate(Update);

            if(existing != multi.getCurrentSample()) {
                triggerRefreshUpdate();
            }
        }
    } else {
        getObj(PlaybackPanel).setProgress(value, false);
    }

    morphDocument->deliverLivePosition(dim, value);
}

bool MorphPanel::requestsDragDetailChange(Slider* slider) {
    const bool pan = slider == &panSlider;
    const auto* morph = dynamic_cast<MorphSlider*>(slider);
    if (!pan && morph == nullptr) {
        return false;
    }
    return MorphSliderUpdatePolicy::requestsDetailChange(getSetting(DrawWave) != 0, pan,
            morph != nullptr && morph->dim == getSetting(CurrentMorphAxis));
}

void MorphPanel::sliderDragEnded(Slider* slider) {
    if (requestsDragDetailChange(slider)) {
        triggerRestoreUpdate();
    }
}

void MorphPanel::sliderDragStarted(Slider* slider) {
    if (requestsDragDetailChange(slider)) {
        triggerReduceUpdate();
    }
}

void MorphPanel::updateCurrentSliderNoCallback(float value) {
    int dim = getSetting(CurrentMorphAxis);

    if(yllwSlider.dim == dim) {
        yllwSlider.setValue(value, dontSendNotification);
    } else if(blueSlider.dim == dim) {
        blueSlider.setValue(value, dontSendNotification);
    } else if(redSlider.dim == dim) {
        redSlider.setValue(value, dontSendNotification);
    }

    cubeDisplay->triggerAsyncUpdate();
}

void MorphPanel::showMessage(float value, MorphSlider* slider) {
    if (slider == &redSlider) {
        int midiKey = Arithmetic::getNoteForValue(value, Range<int>(Constants::LowestMidiNote, Constants::HighestMidiNote));
        String keyStr = MidiMessage::getMidiNoteName(midiKey, true, true, 3);

        showConsoleMsg(keyStr);
    } else if (slider == &blueSlider || slider == &yllwSlider) {
        showConsoleMsg(String(value, 2));
    }
}

void MorphPanel::reduceDetail() {
    getObj(Updater).update(UpdateSources::SourceMorph, ReduceDetail);
}

void MorphPanel::restoreDetail() {
    getObj(Updater).update(UpdateSources::SourceMorph, RestoreDetail);
}

void MorphPanel::doGlobalUIUpdate(bool force) {
    getObj(Updater).update(UpdateSources::SourceMorph, Update);
}

int MorphPanel::getCurrentMidiKey() const {
    return morphDocument->getCurrentMidiKey();
}

void MorphPanel::setKeyValueForNote(int midiNote) {
    DBG("MorphPanel::setKeyValueForNote midiNote=" + String(midiNote));
    morphDocument->setKeyValueForNote(midiNote);
}

void MorphPanel::buttonClicked(Button* button) {
    bool changedLinking = false;

    if (button == &primeYllw || button == &primeRed || button == &primeBlue) {
        getObj(MainPanel).setPrimaryDimension(button == &primeYllw ? Vertex::Time :
                                              button == &primeRed ? Vertex::Red : Vertex::Blue, false);
        doUpdate(SourceMorph);
    } else if (button == &linkYllw) {
        morphDocument->toggleLinked(Vertex::Time, inputOrigin());
        changedLinking = true;
    } else if (button == &linkRed) {
        morphDocument->toggleLinked(Vertex::Red, inputOrigin());
        changedLinking = true;
    } else if (button == &linkBlue) {
        morphDocument->toggleLinked(Vertex::Blue, inputOrigin());
        changedLinking = true;
    } else if (button == &rangeYllw) {
        morphDocument->toggleRangeEnabled(Vertex::Time, inputOrigin());
    } else if (button == &rangeRed) {
        morphDocument->toggleRangeEnabled(Vertex::Red, inputOrigin());
    } else if (button == &rangeBlue) {
        morphDocument->toggleRangeEnabled(Vertex::Blue, inputOrigin());
    }

    if (changedLinking) {
        Interactor* itr = getObj(VertexPropertiesPanel).getCurrentInteractor();

        if(itr != nullptr) {
            itr->setMovingVertsFromSelected();
        }

        cubeDisplay->linkingChanged();
    }

    updateHighlights();
}

void MorphPanel::updateHighlights() {
    int dim = getSetting(CurrentMorphAxis);

    primeYllw.setHighlit(dim == Vertex::Time);
    primeRed .setHighlit(dim == Vertex::Red);
    primeBlue.setHighlit(dim == Vertex::Blue);

    linkYllw.setHighlit(getSetting(LinkYellow) == 1);
    linkRed	.setHighlit(getSetting(LinkRed) == 1);
    linkBlue.setHighlit(getSetting(LinkBlue) == 1);

    getObj(GeneralControls).setLinkHighlight(getSetting(LinkYellow) == 1);

    rangeYllw.setHighlit(usesLineDepthFor(Vertex::Time));
    rangeRed.setHighlit(usesLineDepthFor(Vertex::Red));
    rangeBlue.setHighlit(usesLineDepthFor(Vertex::Blue));
}




float MorphPanel::getPrimaryViewDepth() {
    return morphDocument->getPrimaryViewDepth();
}

float MorphPanel::getDepth(int dim) {
    return morphDocument->getDepth(dim);
}

void MorphPanel::setViewDepth(int dim, float depth) {
    morphDocument->setViewDepth(dim, depth, inputOrigin());
    repaintDepths();
}

void MorphPanel::setValue(int dim, float value) {
    if (morphDocument->setValue(dim, value, inputOrigin())) {
        const int index = dim == Vertex::Time ? 0 : dim == Vertex::Red ? 1 : 2;
        controlValues.at(static_cast<size_t>(index))->display(
                morphDocument->commandValue(dim), morphDocument->snapshot().generation);
    }
}

void MorphPanel::triggerValue(int dim, float value) {
    switch (dim) {
        case Vertex::Time:	yllwSlider.setValue(value, sendNotificationAsync);	break;
        case Vertex::Red:
            DBG("MorphPanel::triggerValue red=" + String(value));
            redSlider.setValue(value, sendNotificationAsync);
            break;
        case Vertex::Blue: 	blueSlider.setValue(value, sendNotificationAsync);	break;
        default: break;
    }
}

void MorphPanel::triggerClick(int button) {
    switch (button) {
        case CycleTour::IdBttnLinkY: 	buttonClicked(&linkYllw); break;
        case CycleTour::IdBttnLinkR: 	buttonClicked(&linkRed); 	break;
        case CycleTour::IdBttnLinkB: 	buttonClicked(&linkBlue); 	break;

        case CycleTour::IdBttnRangeY: 	buttonClicked(&rangeYllw); 	break;
        case CycleTour::IdBttnRangeR: 	buttonClicked(&rangeRed); 	break;
        case CycleTour::IdBttnRangeB: 	buttonClicked(&rangeBlue); 	break;

        case CycleTour::IdBttnPrimeY: 	buttonClicked(&primeYllw); 	break;
        case CycleTour::IdBttnPrimeR: 	buttonClicked(&primeRed); 	break;
        case CycleTour::IdBttnPrimeB: 	buttonClicked(&primeBlue); 	break;
        default: break;
    }
}

bool MorphPanel::readXML(const XmlElement* element) {
    return morphDocument->readXML(element);
}

void MorphPanel::writeXML(XmlElement* element) const {
    morphDocument->writeXML(element);
}

var MorphPanel::writeJSON() const {
    return morphDocument->writeJSON();
}

var MorphPanel::exportAutomationState() const {
    auto json = PresetJson::object();
    auto sliders = PresetJson::object();
    auto viewDepthJson = PresetJson::object();
    auto links = PresetJson::object();
    auto ranges = PresetJson::object();

    json->setProperty("schema", "MorphPanel.v1");

    sliders->setProperty("time", yllwSlider.getValue());
    sliders->setProperty("red", redSlider.getValue());
    sliders->setProperty("blue", blueSlider.getValue());
    sliders->setProperty("pan", panSlider.getValue());
    json->setProperty("sliders", PresetJson::toVar(sliders));

    json->setProperty("primaryAxis", getSettingValue(CurrentMorphAxis));
    json->setProperty("currentMidiKey", getCurrentMidiKey());

    const auto state = morphDocument->snapshot();
    viewDepthJson->setProperty("time", state.viewDepth[0]);
    viewDepthJson->setProperty("red", state.viewDepth[1]);
    viewDepthJson->setProperty("blue", state.viewDepth[2]);
    json->setProperty("viewDepth", PresetJson::toVar(viewDepthJson));

    links->setProperty("time", bool(getSettingValue(LinkYellow)));
    links->setProperty("red", bool(getSettingValue(LinkRed)));
    links->setProperty("blue", bool(getSettingValue(LinkBlue)));
    json->setProperty("linking", PresetJson::toVar(links));

    ranges->setProperty("time", bool(getSettingValue(UseYellowDepth)));
    ranges->setProperty("red", bool(getSettingValue(UseRedDepth)));
    ranges->setProperty("blue", bool(getSettingValue(UseBlueDepth)));
    json->setProperty("rangeEnabled", PresetJson::toVar(ranges));

    return PresetJson::toVar(json);
}

bool MorphPanel::readJSON(const var& object) {
    return morphDocument->readJSON(object);
}

void MorphPanel::morphChanged(const CycleMorphDocument::Change& change) {
    for (int index = 0; index < 4; ++index) {
        auto& control = controlValues[static_cast<size_t>(index)];
        if ((change.touched & (1u << index)) != 0 && control->precedes(change.snapshot.generation)) {
            const double value = change.snapshot.values[static_cast<size_t>(index)];
            control->display(change.fromRestore && index < 3 ? double(float(value)) : value,
                    change.snapshot.generation);
        }
    }
    if ((change.touched & CycleMorphDocument::Policy) != 0) {
        updateHighlights();
        cubeDisplay->linkingChanged();
    }
    if ((change.touched & CycleMorphDocument::Depths) != 0) {
        repaintDepths();
    }
    if (change.fromRestore || (change.touched & (CycleMorphDocument::Time | CycleMorphDocument::Red
            | CycleMorphDocument::Blue)) != 0) {
        updateCube();
    }
}


void MorphPanel::repaintDepths() {
    yllwSlider.repaint();
    redSlider.repaint();
    blueSlider.repaint();
}

void MorphPanel::redDimUpdated(float value) {
    redSlider.setCurrentValue(value);
}

void MorphPanel::blueDimUpdated(float value) {
    blueSlider.setCurrentValue(value);
}

void MorphPanel::setSelectedCube(Vertex* vert, VertCube* cube, int scratchChannel, bool isEnvelope) {
    int selectedIdx = cube == nullptr ? -1 : cube->indexOf(vert);
    cubeDisplay->update(cube, selectedIdx, scratchChannel, isEnvelope);
}

void MorphPanel::updateCube() const {
    cubeDisplay->triggerAsyncUpdate();
}

void MorphPanel::setRedBlueStrings(const String& redStr, const String& blueStr) {
    redSlider.name = redStr;
    blueSlider.name = blueStr;

    redSlider.repaint();
    blueSlider.repaint();
}

Component* MorphPanel::getComponent(int which) {
    switch (which) {
        case CycleTour::TargVertCube:	return cubeDisplay.get();
        case CycleTour::TargLinkArea:	return linkCO.get();
        case CycleTour::TargLinkY:		return &linkYllw;
        case CycleTour::TargLinkR:		return &linkRed;
        case CycleTour::TargLinkB:		return &linkBlue;

        case CycleTour::TargPrimeArea:	return dimCO.get();
        case CycleTour::TargPrimeY:		return &primeYllw;
        case CycleTour::TargPrimeR:		return &primeRed;
        case CycleTour::TargPrimeB:		return &primeBlue;

        case CycleTour::TargSlidersArea:return &slidersArea;
        case CycleTour::TargSliderY:	return &yllwSlider;
        case CycleTour::TargSliderR:	return &redSlider;
        case CycleTour::TargSliderB:	return &blueSlider;
        case CycleTour::TargSliderPan:	return &panSlider;

        case CycleTour::TargRangeArea:	return rangeCO.get();
        case CycleTour::TargRangeY:		return &rangeYllw;
        case CycleTour::TargRangeR:		return &rangeRed;
        case CycleTour::TargRangeB:		return &rangeBlue;
        default: break;
    }

    return nullptr;
}

int MorphPanel::getPrimaryDimension() {
    return morphDocument->getPrimaryDimension();
}

bool MorphPanel::usesLineDepthFor(int dim) {
    return morphDocument->usesLineDepthFor(dim);
}

float MorphPanel::getDistortedTime(int chan) {
    return getObj(VisualDsp).getScratchPosition(chan);
}
