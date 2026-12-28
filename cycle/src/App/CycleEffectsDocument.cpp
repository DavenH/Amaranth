#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>

#include "CycleEffectsDocument.h"
#include "../Audio/Effects/Delay.h"
#include "../Audio/Effects/Equalizer.h"
#include "../Audio/Effects/IrModeller.h"
#include "../Audio/Effects/Reverb.h"
#include "../Audio/Effects/Unison.h"
#include "../Audio/Effects/WaveShaper.h"

CycleEffectsDocument::CycleEffectsDocument(
        SingletonRepo* repo, Document& document, juce::CriticalSection& audioLock,
        IrModeller& ir, Unison& unison, Waveshaper& waveshaper,
        CycDelay& delay, ReverbEffect& reverb, Equalizer& equalizer) :
        SingletonAccessor (repo, "CycleEffectsDocument")
    ,   document          (&document)
    ,   audioLock         (audioLock)
    ,   ir                (ir)
    ,   unison            (unison)
    ,   waveshaper        (waveshaper)
    ,   delay             (delay)
    ,   reverb            (reverb)
    ,   equalizer         (equalizer) {
    document.bindSection(*this, *this, "effects", "EffectGuiRegistry");
}

CycleEffectsDocument::~CycleEffectsDocument() {
    masterReference.clear();
    detach();
}

void CycleEffectsDocument::detach() {
    if (document != nullptr) {
        document->unbindSection(*this);
        document = nullptr;
    }
}

CycleEffectsDocument::Subscription::Subscription(CycleEffectsDocument& owner, Listener& listener) :
        owner    (&owner)
    ,   listener (&listener) {
}

CycleEffectsDocument::Subscription::~Subscription() {
    if (auto* source = owner.get()) {
        source->listeners.remove(listener);
    }
}

std::unique_ptr<CycleEffectsDocument::Subscription> CycleEffectsDocument::subscribe(Listener& listener) {
    jassert(!listeners.contains(&listener));
    auto subscription = std::unique_ptr<Subscription>(new Subscription(*this, listener));
    listeners.add(&listener);
    return subscription;
}

bool CycleEffectsDocument::finishRead(const Effect& effect, Format format, bool accepted) {
    listeners.call(&Listener::effectRestored, &effect, format, accepted);
    return accepted;
}

void CycleEffectsDocument::writeXML(juce::XmlElement* element) const {
    auto* effects = element->createNewChildElement("Effects");
    ir.parameters().writeXML(effects);
    unison.writeXML(effects);
    waveshaper.parameters().writeXML(effects);
    delay.parameters().writeXML(effects);
    reverb.parameters().writeXML(effects);
    equalizer.parameters().writeXML(effects);
}

bool CycleEffectsDocument::readXML(const juce::XmlElement* element) {
    const auto* effects = element->getChildByName("Effects");
    if (effects == nullptr) {
        return false;
    }
    if (!finishRead(ir, Format::XML, ir.parameters().readXML(effects))) {
        return false;
    }
    if (!finishRead(unison, Format::XML, unison.readXML(effects))) {
        return false;
    }
    if (!finishRead(waveshaper, Format::XML, waveshaper.parameters().readXML(effects))) {
        return false;
    }
    if (!readDirectXML(delay, delay.parameters(), effects)) {
        return false;
    }
    if (!readDirectXML(reverb, reverb.parameters(), effects)) {
        return false;
    }
    return readDirectXML(equalizer, equalizer.parameters(), effects);
}

juce::var CycleEffectsDocument::writeJSON() const {
    auto result = PresetJson::object();
    result->setProperty("ImpulseModeller", ir.parameters().writeJSON());
    result->setProperty("Unison", unison.writeJSON());
    result->setProperty("Waveshaper", waveshaper.parameters().writeJSON());
    result->setProperty("Delay", delay.parameters().writeJSON());
    result->setProperty("Reverb", reverb.parameters().writeJSON());
    result->setProperty("EQ", equalizer.parameters().writeJSON());
    return PresetJson::toVar(result);
}

bool CycleEffectsDocument::readJSON(const juce::var& value) {
    bool accepted = true;
    accepted &= finishRead(ir, Format::JSON, ir.parameters().readJSON(PresetJson::property(value, "ImpulseModeller")));
    accepted &= finishRead(unison, Format::JSON, unison.readJSON(PresetJson::property(value, "Unison")));
    accepted &= finishRead(waveshaper, Format::JSON, waveshaper.parameters().readJSON(PresetJson::property(value, "Waveshaper")));
    accepted &= readDirectJSON(delay, delay.parameters(), PresetJson::property(value, "Delay"));
    accepted &= readDirectJSON(reverb, reverb.parameters(), PresetJson::property(value, "Reverb"));
    accepted &= readDirectJSON(equalizer, equalizer.parameters(), PresetJson::property(value, "EQ"));
    return accepted;
}

bool CycleEffectsDocument::readDirectXML(
        const Effect& effect, EffectParameterState& state, const juce::XmlElement* registry) {
    const juce::ScopedLock command(audioLock);
    return finishRead(effect, Format::XML, state.readXML(registry, document->getVersionValue()));
}

bool CycleEffectsDocument::readDirectJSON(
        const Effect& effect, EffectParameterState& state, const juce::var& value) {
    const juce::ScopedLock command(audioLock);
    return finishRead(effect, Format::JSON, state.readJSON(value, document->getVersionValue()));
}
