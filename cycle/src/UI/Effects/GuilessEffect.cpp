#include <App/Doc/Document.h>
#include <App/SingletonRepo.h>
#include <Design/Updating/Updater.h>
#include <UI/MiscGraphics.h>
#include <UI/Widgets/Knob.h>
#include <Util/Util.h>

#include "GuilessEffect.h"

#include "../../App/CycleTour.h"

#include "../../Audio/Effects/AudioEffect.h"
#include "../../Audio/Effects/EffectParameterState.h"
#include "../CycleGraphicsUtils.h"
#include "../Presentation/EffectRowPresentation.h"

GuilessEffect::GuilessEffect(const String& name, const String& displayName, int numParams,
                             SingletonRepo* repo, Effect* effect, int fxEnum, int source) :
        SingletonAccessor (repo, name)
    ,   Worker            (repo, name)
    ,   fxEnum            (fxEnum)
    ,   updateSource      (source)
    ,   minTitleSize      (50)
    ,   enabled           (false)
    ,   haveInitialised   (false)
    ,   effect            (effect)
    ,   font              (FontOptions(EffectRowPresentation::titleStyle().fontHeight,
                                       EffectRowPresentation::titleStyle().fontStyle))
    ,   name              (name)
    ,   title             (repo, displayName.toUpperCase())
    ,   enableButton      (5, 5, this, repo, "Enable effect") {
    addAndMakeVisible(&enableButton);
    addAndMakeVisible(&title);

    const auto titleRole = EffectRowPresentation::titleStyle();
    title.setColorHSV(titleRole.saturation, titleRole.brightness);
    title.setOffsets(titleRole.insetOffset.x, titleRole.insetOffset.y);
}

void GuilessEffect::init() {
    paramGroup->listenToKnobs();
    paramGroup->addKnobsTo(this);
}

void GuilessEffect::paint(Graphics& g) {
    getObj(CycleGraphicsUtils).fillBlackground(this, g);

    const auto gradient = EffectRowPresentation::backdrop(getWidth(), getHeight());
    g.setGradientFill(ColourGradient(gradient.inner, gradient.centre.x, gradient.centre.y,
                                     gradient.outer, gradient.edge.x, gradient.edge.y, gradient.radial));
    g.fillRect(gradient.bounds);
    paintKnobNames(g);

    Array<Rectangle<int> > rects = getOutlinableRects();

    g.setColour(Colour::greyLevel(0.05f));
    for(auto rect : rects) {
        Path strokePath;
        strokePath.addRoundedRectangle(rect.getX(), rect.getY(), rect.getWidth() + 1, rect.getHeight() + 1, 2.f);
        strokePath.applyTransform(AffineTransform::translation(-0.5f, -0.5f));

        g.strokePath(strokePath, PathStrokeType(1.f));
    }
}

void GuilessEffect::paintKnobNames(Graphics& g) {
    const auto* silkscreen = getObj(MiscGraphics).getSilkscreen();
    for (int index : getApplicableKnobs()) {
        const auto* knob = paramGroup->getKnob<Knob>(index);
        const String text = getKnobName(index);
        const auto spec = EffectRowPresentation::knobName(
                knob->getBounds(), int(Util::getStringWidth(*silkscreen, text)));
        const auto shadow = spec.baseline + spec.shadowOffset;
        g.setFont(*silkscreen);
        g.setColour(spec.shadowInk);
        g.drawSingleLineText(text, shadow.x, shadow.y);
        g.setColour(spec.ink);
        g.drawSingleLineText(text, spec.baseline.x, spec.baseline.y);
    }
}

Array<Rectangle<int> > GuilessEffect::getOutlinableRects() {
    return {};
}

Array<int> GuilessEffect::getApplicableKnobs() {
    Array<int> a;

    for (int i = 0; i < paramGroup->getNumParams(); ++i) {
        a.add(i);
    }

    return a;
}

void GuilessEffect::setEffectEnabled(bool enabled, bool sendUIUpdate, bool sendDspUpdate) {
    if (!Util::assignAndWereDifferent(this->enabled, (int) enabled)) {
        return;
    }

    effectEnablementChanged(sendUIUpdate, sendDspUpdate);
    enableButton.setHighlit(this->enabled);
}

void GuilessEffect::buttonClicked(Button* button) {
    if (button == &enableButton) {
        setEffectEnabled(!isEffectEnabled(), true, true);
    }
}

void GuilessEffect::restoreDetail() {
    DBG(name + "::restoreDetail source=" + String(updateSource));
    getObj(Updater).update(updateSource, RestoreDetail);
}

void GuilessEffect::reduceDetail() {
    DBG(name + "::reduceDetail source=" + String(updateSource));
    getObj(Updater).update(updateSource, ReduceDetail);
}

void GuilessEffect::doGlobalUIUpdate(bool force) {
    DBG(name + "::doGlobalUIUpdate"
        + String(" source=") + String(updateSource)
        + " force=" + String(force ? 1 : 0));
    getObj(Updater).update(updateSource);
}


void GuilessEffect::resized() {
    auto frame = EffectRowPresentation::frame(getWidth(), getHeight(), title.getFullSize(), minTitleSize);
    title.setBounds(frame.title);
    enableButton.setBounds(frame.enable);
    setExtraTitleElements(frame.extraTitle);
    setExtraRightElements(frame.remaining);

    Array<int> knobIdcs = getApplicableKnobs();
    const auto layout = EffectRowPresentation::knobLayout(frame.remaining, getWidth(), getHeight(), knobIdcs.size());
    layoutKnobs(layout.remaining, knobIdcs, layout.size, layout.spacing);
}

void GuilessEffect::layoutKnobs(Rectangle<int> rect, Array<int>& knobIdcs, int knobSize, int knobSpacing) {
    EffectRowPresentation::KnobLayout layout { rect, knobSize, knobSpacing };
    for (int knobIdc : knobIdcs) {
        paramGroup->getKnob<Slider>(knobIdc)->setBounds(layout.next());
    }
}

void GuilessEffect::effectEnablementChanged(bool sendUIUpdate, bool sendDspUpdate) {
    DBG(name + "::effectEnablementChanged"
        + String(" enabled=") + String(isEffectEnabled() ? 1 : 0)
        + " ui=" + String(sendUIUpdate ? 1 : 0)
        + " dsp=" + String(sendDspUpdate ? 1 : 0));

    if (sendUIUpdate) {
        paramGroup->forceNextUIUpdate = true;
        paramGroup->triggerRefreshUpdate();
    }
}

bool GuilessEffect::updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) {
    DBG(name + "::updateDsp"
        + String(" knob=") + String(knobIndex)
        + " value=" + String(knobValue, 6)
        + " further=" + String(doFurtherUpdate ? 1 : 0)
        + " enabled=" + String(isEffectEnabled() ? 1 : 0));

    bool changed = effect->paramChanged(knobIndex, knobValue, doFurtherUpdate);
    DBG(name + "::updateDsp result changed=" + String(changed ? 1 : 0));

    return changed;
}

bool GuilessEffect::shouldTriggerGlobalUpdate(Slider* slider) {
    return isEffectEnabled();
}

Component* GuilessEffect::getComponent(int which) {
    if (isPositiveAndBelow(which, paramGroup->getNumParams())) {
        return paramGroup->getKnob<Slider>(which);
    }

    if (which == CycleTour::TargEffectEnable) {
        return &enableButton;
    }

    return nullptr;
}

String GuilessEffect::getKnobName(int index) const {
    return {};
}

DirectEffectUI::DirectEffectUI(const String& name, const String& displayName, SingletonRepo* repo,
                               Effect& effect, EffectParameterState& parameters, int fxEnum,
                               int source) :
        GuilessEffect   (name, displayName, parameters.parameterCount(), repo, &effect, fxEnum, source)
    ,   parameterState  (parameters) {
}

void DirectEffectUI::init() {
    GuilessEffect::init();
    paramGroup->setValueSource(parameterState.valueView());
    refreshParameterDisplays();
    documentSubscription.reset();
    documentSubscription = getObj(CycleEffectsDocument).subscribe(*this);
}

void DirectEffectUI::effectRestored(
        const Effect* source, CycleEffectsDocument::Format format, bool accepted) {
    if (source == effect.get() && (format == CycleEffectsDocument::Format::XML || accepted)) {
        refreshParameterDisplays();
    }
}

bool DirectEffectUI::isEffectEnabled() const {
    return parameterState.isEnabled();
}

void DirectEffectUI::setEffectEnabled(bool value, bool sendUIUpdate, bool sendDspUpdate) {
    if (parameterState.setEnabled(value)) {
        effectEnablementChanged(sendUIUpdate, sendDspUpdate);
    }
    enableButton.setHighlit(isEffectEnabled());
}

bool DirectEffectUI::updateDsp(int index, double value, bool doFurtherUpdate) {
    const ScopedLock lock(getObj(SynthAudioSource).getLock());
    return parameterState.setParameter(index, value, doFurtherUpdate).dspSignificant;
}

void DirectEffectUI::overrideValueOptionally(int index, double& value) {
    parameterState.overrideRestoredValue(index, value, getObj(Document).getVersionValue());
}

void DirectEffectUI::finishedUpdatingAllSliders() {
    const ScopedLock lock(getObj(SynthAudioSource).getLock());
    parameterState.finishRestore();
}

void DirectEffectUI::writeXML(XmlElement* element) const {
    parameterState.writeXML(element);
}

bool DirectEffectUI::readXML(const XmlElement* element) {
    const ScopedLock lock(getObj(SynthAudioSource).getLock());
    const bool result = parameterState.readXML(element, getObj(Document).getVersionValue());
    effectRestored(effect.get(), CycleEffectsDocument::Format::XML, result);
    return result;
}

var DirectEffectUI::writeJSON() const {
    return parameterState.writeJSON();
}

bool DirectEffectUI::readJSON(const var& object) {
    const ScopedLock lock(getObj(SynthAudioSource).getLock());
    const bool result = parameterState.readJSON(object, getObj(Document).getVersionValue());
    effectRestored(effect.get(), CycleEffectsDocument::Format::JSON, result);
    return result;
}

double DirectEffectUI::parameterDefault(int index) const {
    return parameterState.resetValue(index);
}

void DirectEffectUI::refreshParameterDisplays() {
    for (int index = 0; index < parameterState.parameterCount(); ++index) {
        paramGroup->setKnobDisplayValue(index, parameterState.parameterValue(index));
    }
    enableButton.setHighlit(isEffectEnabled());
    repaint();
}
