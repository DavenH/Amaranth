#include <utility>

#include <App/Doc/PresetJson.h>

#include "Unison.h"

namespace {
    class RestoredKnobs : public ParameterValueCodec::Target {
    public:
        explicit RestoredKnobs(Unison& unison) : unison(unison) {
        }

        int parameterCount() const override { return Unison::numParams; }
        double parameterValue(int index) const override { return unison.parameterValue(index); }
        void restoreParameter(int index, double value) override {
            unison.setParameter(index, value, 0, index == Unison::numParams - 1);
        }
        void finishedRestoringParameters() override {
        }

    private:
        Unison& unison;
    };

    class XmlKnobs : public ParameterValueCodec::Values {
    public:
        explicit XmlKnobs(const Unison::Snapshot& state) : state(state) {
        }

        int parameterCount() const override { return Unison::Jitter + 1; }
        double parameterValue(int index) const override { return state.parameterValue(index); }

    private:
        const Unison::Snapshot& state;
    };
}

int Unison::voiceCount() const {
    const juce::ScopedLock lock(stateMutex);
    return static_cast<int>(graphicParams.voices.size());
}

std::uint64_t Unison::revision() const {
    const juce::ScopedLock lock(stateMutex);
    return stateRevision;
}

std::uint64_t Unison::restorationGeneration() const {
    const juce::ScopedLock lock(stateMutex);
    return loadGeneration;
}

Unison::WorkCounts Unison::workCounts() const {
    const juce::ScopedLock lock(stateMutex);
    return work;
}

double Unison::parameterValue(int index) const {
    const juce::ScopedLock lock(stateMutex);
    return isPositiveAndBelow(index, numParams) ? parameterValues[(size_t) index] : 0.0;
}

double Unison::parameterValue(int index, int voiceIndex) const {
    const juce::ScopedLock lock(stateMutex);
    if (!isPositiveAndBelow(index, numParams)) {
        return 0.0;
    }
    if (isGroupMode() || (index != Fine && index != Pan && index != Phase)) {
        return parameterValues[(size_t) index];
    }
    if (!isPositiveAndBelow(voiceIndex, (int) graphicParams.voices.size())) {
        return 0.0;
    }
    const auto& voice = graphicParams.voices[(size_t) voiceIndex];
    const float target = index == Fine ? voice.finePct : index == Pan ? voice.pan : voice.phase;
    const double value = jlimit(0.0, 1.0, double(target));
    const double projected = parameterValues[(size_t) index];
    // Retain command precision only when the saved projection describes this target.
    return float(projected) == float(value) ? projected : value;
}

double Unison::resetValue(int index) {
    return isPositiveAndBelow(index, numParams) ? defaultParameters[(size_t) index] : 0.0;
}

void Unison::projectVoiceParameters(int voiceIndex) {
    const CommandLock lock(*this);
    if (isGroupMode() || !isPositiveAndBelow(voiceIndex, voiceCount())) {
        return;
    }
    const auto& voice = graphicParams.voices[(size_t) voiceIndex];
    parameterValues[Pan] = jlimit(0.0, 1.0, double(voice.pan));
    parameterValues[Phase] = jlimit(0.0, 1.0, double(voice.phase));
    parameterValues[Fine] = jlimit(0.0, 1.0, double(voice.finePct));
    ++stateRevision;
}

void Unison::projectModePhase(int voiceIndex) {
    const CommandLock lock(*this);
    if (isGroupMode()) {
        parameterValues[Phase] = jlimit(0.0, 1.0, double(graphicParams.phaseScale));
        ++stateRevision;
    } else if (isPositiveAndBelow(voiceIndex, voiceCount())) {
        parameterValues[Phase] = jlimit(0.0, 1.0, double(graphicParams.voices[(size_t) voiceIndex].phase));
        ++stateRevision;
    }
}

Unison::SnapshotCapture::SnapshotCapture(const Unison& unison) :
        unison      (unison)
    ,   captureLock (unison.captureMutex) {
    const juce::ScopedLock lock(unison.stateMutex);
    auto& capture = unison.captureState;
    count = unison.graphicParams.voices.size();
    jassert(capture.voices.size() >= count);
    result.parameters = unison.parameterValues;
    result.enabled = unison.isEnabled();
    result.groupMode = unison.isGroupMode();
    result.revision = unison.stateRevision;
    ++capture.generation;
    capture.count = count;
    capture.next = 0;
    capture.active = count != 0;
    ++unison.work.snapshotRegistrations;
}

Unison::SnapshotCapture::~SnapshotCapture() {
    if (captureLock.owns_lock()) {
        const juce::ScopedLock lock(unison.stateMutex);
        unison.captureState.active = false;
    }
}

bool Unison::SnapshotCapture::copyNextVoice() {
    if (next == count) {
        return false;
    }
    if (result.voices.empty()) {
        result.voices.resize(count);
    }
    const juce::ScopedLock lock(unison.stateMutex);
    auto& capture = unison.captureState;
    const auto& saved = capture.voices[next];
    result.voices[next] = saved.generation == capture.generation
            ? saved.value : unison.graphicParams.voices[next];
    capture.next = ++next;
    capture.active = next != count;
    ++unison.work.snapshotVoiceCopies;
    return true;
}

Unison::Snapshot Unison::SnapshotCapture::finish() && {
    jassert(captureLock.owns_lock());
    while (copyNextVoice()) {
    }
    captureLock.unlock();
    return std::move(result);
}

void Unison::prepareSnapshotStorage() {
    if (captureState.voices.size() < graphicParams.voices.size()) {
        captureState.voices.resize(graphicParams.voices.size());
    }
}

void Unison::preserveSnapshotVoice(size_t index) {
    if (!captureState.active || index < captureState.next || index >= captureState.count) {
        return;
    }
    auto& saved = captureState.voices[index];
    if (saved.generation != captureState.generation) {
        saved.value = graphicParams.voices[index];
        saved.generation = captureState.generation;
        ++work.snapshotVoicePreservations;
    }
}

void Unison::preserveSnapshotRange(size_t first, size_t end) {
    if (captureState.active) {
        const auto begin = juce::jmax(first, captureState.next);
        const auto limit = juce::jmin(end, captureState.count);
        for (size_t index = begin; index < limit; ++index) {
            preserveSnapshotVoice(index);
        }
    }
}

Unison::SnapshotCapture Unison::beginSnapshot() const {
    return SnapshotCapture(*this);
}

Unison::Snapshot Unison::snapshot() const {
    return beginSnapshot().finish();
}

double Unison::Snapshot::parameterValue(int index) const {
    return isPositiveAndBelow(index, numParams) ? parameters[(size_t) index] : 0.0;
}

juce::var Unison::Snapshot::writeJSON() const {
    auto json = PresetJson::object();
    juce::Array<juce::var> entries;
    json->setProperty("enabled", enabled);
    json->setProperty("groupMode", groupMode);
    json->setProperty("knobs", ParameterValueCodec::writeJSON(*this));
    for (const auto& data : voices) {
        auto voice = PresetJson::object();
        voice->setProperty("fine", data.finePct);
        voice->setProperty("pan", data.pan);
        voice->setProperty("phase", data.phase);
        entries.add(PresetJson::toVar(voice));
    }
    json->setProperty("voices", juce::var(entries));
    return PresetJson::toVar(json);
}

void Unison::Snapshot::writeXML(juce::XmlElement* registry) const {
    auto* effect = registry->createNewChildElement("UnisonUI");
    ParameterValueCodec::writeXML(*effect, XmlKnobs(*this));
    auto* data = effect->createNewChildElement("VoiceData");
    for (const auto& voice : voices) {
        auto* entry = data->createNewChildElement("data");
        entry->setAttribute("fine", voice.finePct);
        entry->setAttribute("pan", voice.pan);
        entry->setAttribute("phase", voice.phase);
    }
    effect->setAttribute("mode", groupMode);
    effect->setAttribute("enabled", enabled);
}

juce::var Unison::writeJSON() const {
    return snapshot().writeJSON();
}

void Unison::writeXML(juce::XmlElement* registry) const {
    snapshot().writeXML(registry);
}

void Unison::finishLoad(bool oldGroup, bool group) {
    if (!group) {
        projectVoiceParameters(0);
    }
    if (oldGroup != group) {
        projectModePhase(0);
    }
    reconcileLoadedState();
    const CommandLock lock(*this);
    ++loadGeneration;
}

bool Unison::readJSON(const juce::var& object) {
    if (PresetJson::getObject(object) == nullptr) {
        return false;
    }
    const bool oldGroup = isGroupMode();
    const bool group = PresetJson::boolProperty(object, "groupMode", true);
    resetParameters();
    setEnabled(PresetJson::boolProperty(object, "enabled", false));
    setGroupMode(true);
    RestoredKnobs target(*this);
    (void) ParameterValueCodec::readJSON(PresetJson::property(object, "knobs"), target);
    setGroupMode(group);

    if (const auto* entries = PresetJson::getArray(PresetJson::property(object, "voices"))) {
        std::vector<UnivoiceData> voices;
        for (const auto& entry : *entries) {
            voices.emplace_back(PresetJson::doubleProperty(entry, "pan", 0.5),
                                PresetJson::doubleProperty(entry, "fine", 0.5),
                                PresetJson::doubleProperty(entry, "phase", 0.5));
        }
        if (!voices.empty() && !group) {
            setVoices(voices);
        }
    }
    finishLoad(oldGroup, group);
    return true;
}

bool Unison::readXML(const juce::XmlElement* registry) {
    const auto* effect = registry->getChildByName("UnisonUI");
    if (effect == nullptr) {
        if (isGroupMode()) {
            for (int index = 0; index <= Jitter; ++index) {
                setParameter(index, 0.5, 0, index == numParams - 1);
            }
            reconcileLoadedState();
        }
        return true;
    }

    const bool oldGroup = isGroupMode();
    const bool group = effect->getBoolAttribute("mode", true);
    resetParameters();
    setEnabled(effect->getBoolAttribute("enabled"));
    setGroupMode(true);
    RestoredKnobs target(*this);
    (void) ParameterValueCodec::readXML(*effect, target);
    setGroupMode(group);
    if (const auto* entries = effect->getChildByName("VoiceData")) {
        std::vector<UnivoiceData> voices;
        for (const auto* entry : entries->getChildWithTagNameIterator("data")) {
            voices.emplace_back(entry->getDoubleAttribute("pan", 0.5),
                                entry->getDoubleAttribute("fine", 0.5),
                                entry->getDoubleAttribute("phase", 0.5));
        }
        if (!voices.empty() && !group) {
            setVoices(voices);
        }
    } else if (group) {
        trimVoicesToOrder();
    } else {
        setVoiceData(0, 0.5f, 0.5f, 0.5f);
    }
    finishLoad(oldGroup, group);
    return true;
}
