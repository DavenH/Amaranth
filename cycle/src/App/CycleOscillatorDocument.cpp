#include <cmath>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <Audio/CycleDsp/EffectParameterMapping.h>

#include "CycleOscillatorDocument.h"
#include "../Audio/SynthAudioSource.h"

class CycleOscillatorDocument::RestoreTarget final : public ParameterValueCodec::Target {
public:
    explicit RestoreTarget(CycleOscillatorDocument& owner) : owner(owner) {
    }

    [[nodiscard]] int parameterCount() const override { return numParameters; }
    [[nodiscard]] double parameterValue(int index) const override { return owner.commandValue(index); }

    void restoreParameter(int index, double value) override {
        if (owner.applyParameter(index, value)) {
            touched |= 1u << index;
        }
    }

    void finishedRestoringParameters() override {
        owner.notify(touched, DisplayDelivery::Immediate);
    }

private:
    unsigned touched {};
    CycleOscillatorDocument& owner;
};

CycleOscillatorDocument::CycleOscillatorDocument(
        SingletonRepo* repo, Document& document, SynthAudioSource& source) :
        SingletonAccessor (repo, "CycleOscillatorDocument")
    ,   document          (&document)
    ,   source            (source) {
    document.bindSection(*this, *this, "oscControls", "OscControlPanel");
}

CycleOscillatorDocument::~CycleOscillatorDocument() {
    masterReference.clear();
    detach();
}

void CycleOscillatorDocument::init() {
    applyStartupDefaults();
}

void CycleOscillatorDocument::applyStartupDefaults() {
    if (startupApplied) {
        return;
    }
    startupApplied = true;
    // A command accepted before startup is authoritative; creating a view never resets it.
    for (int index = 0; index < numParameters; ++index) {
        if ((snapshot().appliedMask & (1u << index)) == 0) {
            setParameter(index, 0.5, DisplayDelivery::Immediate);
        }
    }
}

bool CycleOscillatorDocument::setParameter(
        int index, double value, DisplayDelivery delivery, const Subscription* origin) {
    if (!applyParameter(index, value)) {
        return false;
    }
    notify(1u << index, delivery, origin);
    return true;
}

bool CycleOscillatorDocument::applyParameter(int index, double value) {
    if (!juce::isPositiveAndBelow(index, numParameters) || !std::isfinite(value)) {
        return false;
    }
    const juce::ScopedLock command(source.getLock());
    switch (index) {
        case Volume:
            source.paramChanged(Synthesizer::VolumeParam, CycleDsp::outputGain(float(value)));
            break;
        case Octave:
            source.paramChanged(Synthesizer::OctaveParam, scaleOctave(float(value)));
            break;
        case Speed:
            source.paramChanged(Synthesizer::SpeedParam, float(CycleDsp::voiceLengthSeconds(float(value))));
            break;
        default:
            return false;
    }
    state.commands[static_cast<size_t>(index)] = value;
    state.appliedMask |= 1u << index;
    return true;
}

void CycleOscillatorDocument::setLengthInSeconds(float seconds) {
    const float unitValue = CycleDsp::voiceLengthUnitValue(seconds);
    {
        const juce::ScopedLock command(source.getLock());
        state.commands[Speed] = unitValue;
        state.appliedMask |= 1u << Speed;
        source.publishVoiceLengthSeconds(float(CycleDsp::voiceLengthSeconds(unitValue)));
    }
    notify(1u << Speed, DisplayDelivery::Immediate);
}

float CycleOscillatorDocument::scaleOctave(float value) {
    return (float) ::roundToInt(4 * (value - 0.5f) + 0.5f);
}

CycleOscillatorDocument::Snapshot CycleOscillatorDocument::snapshot() const {
    const juce::ScopedLock read(source.getLock());
    return state;
}

double CycleOscillatorDocument::commandValue(int index) const {
    return snapshot().commandValue(index);
}

double CycleOscillatorDocument::normalizedValue(int index) const {
    return snapshot().parameterValue(index);
}

int CycleOscillatorDocument::Snapshot::parameterCount() const {
    return appliedMask == 0 ? 0 : numParameters;
}

double CycleOscillatorDocument::Snapshot::commandValue(int index) const {
    return juce::isPositiveAndBelow(index, numParameters) ? commands[static_cast<size_t>(index)] : 0.0;
}

double CycleOscillatorDocument::Snapshot::parameterValue(int index) const {
    return juce::jlimit(0.0, 1.0, commandValue(index));
}

juce::var CycleOscillatorDocument::Snapshot::writeJSON() const {
    auto result = PresetJson::object();
    result->setProperty("knobs", ParameterValueCodec::writeJSON(*this));
    return PresetJson::toVar(result);
}

void CycleOscillatorDocument::Snapshot::writeXML(juce::XmlElement* element) const {
    ParameterValueCodec::writeXML(*element->createNewChildElement("OscControls"), *this);
}

juce::var CycleOscillatorDocument::writeJSON() const {
    return snapshot().writeJSON();
}

void CycleOscillatorDocument::writeXML(juce::XmlElement* element) const {
    snapshot().writeXML(element);
}

bool CycleOscillatorDocument::readJSON(const juce::var& value) {
    RestoreTarget target(*this);
    return ParameterValueCodec::readJSON(PresetJson::property(value, "knobs"), target);
}

bool CycleOscillatorDocument::readXML(const juce::XmlElement* element) {
    const auto* controls = element->getChildByName("OscControls");
    if (controls == nullptr) {
        return false;
    }
    RestoreTarget target(*this);
    return ParameterValueCodec::readXML(*controls, target);
}

void CycleOscillatorDocument::notify(
        unsigned touched, DisplayDelivery delivery, const Subscription* origin) {
    if (touched != 0) {
        auto* excluded = origin != nullptr && origin->owner.get() == this ? origin->listener : nullptr;
        listeners.callExcluding(excluded, &Listener::oscillatorChanged, touched, delivery);
    }
}

CycleOscillatorDocument::Subscription::Subscription(CycleOscillatorDocument& owner, Listener& listener) :
        owner    (&owner)
    ,   listener (&listener) {
}

CycleOscillatorDocument::Subscription::~Subscription() {
    if (auto* source = owner.get()) {
        source->listeners.remove(listener);
    }
}

int CycleOscillatorDocument::Subscription::parameterCount() const {
    return numParameters;
}

double CycleOscillatorDocument::Subscription::parameterValue(int index) const {
    if (auto* source = owner.get()) {
        return source->commandValue(index);
    }
    return 0.0;
}

std::unique_ptr<CycleOscillatorDocument::Subscription> CycleOscillatorDocument::subscribe(Listener& listener) {
    jassert(!listeners.contains(&listener));
    auto subscription = std::unique_ptr<Subscription>(new Subscription(*this, listener));
    listeners.add(&listener);
    return subscription;
}

void CycleOscillatorDocument::detach() {
    if (document != nullptr) {
        document->unbindSection(*this);
        document = nullptr;
    }
}
