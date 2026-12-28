#include <cmath>
#include <utility>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/Settings.h>
#include <Util/Arithmetic.h>

#include "CycleMorphDocument.h"
#include "../Audio/ModulationService.h"
#include "../Util/CycleEnums.h"

namespace {
    constexpr const char* names[] { "time", "red", "blue" };
    constexpr int dimensions[] { Vertex::Time, Vertex::Red, Vertex::Blue };

    int coordinateIndex(int dimension) {
        switch (dimension) {
            case Vertex::Time: return 0;
            case Vertex::Red: return 1;
            case Vertex::Blue: return 2;
            default: return -1;
        }
    }
    constexpr std::array<int, 3> links { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue };
    constexpr std::array<int, 3> ranges { AppSettings::UseYellowDepth, AppSettings::UseRedDepth, AppSettings::UseBlueDepth };

    juce::Range<int> midiRange() {
        return { Constants::LowestMidiNote, Constants::HighestMidiNote };
    }

    template<typename Values>
    juce::var dimensionState(const Values& values) {
        auto result = PresetJson::object();
        for (int index = 0; index < 3; ++index) {
            result->setProperty(names[index], float(values[static_cast<size_t>(index)]));
        }
        return PresetJson::toVar(result);
    }
}

CycleMorphDocument::CycleMorphDocument(
        SingletonRepo* repo, Document& document, Settings& settings, ModulationService& modulation) :
        SingletonAccessor (repo, "CycleMorphDocument")
    ,   document          (&document)
    ,   settings          (settings)
    ,   modulation        (modulation) {
    static_assert(std::atomic<float>::is_always_lock_free, "Live morph coordinates require lock-free publication");
    publishCoordinates();
    document.bindSection(*this, *this, "morphPanel", "MorphPanel");
}

CycleMorphDocument::~CycleMorphDocument() {
    masterReference.clear();
    detach();
}

void CycleMorphDocument::init() {
    applyStartupDefaults();
}

void CycleMorphDocument::applyStartupDefaults() {
    {
        const juce::ScopedLock lock(gate);
        if (startupApplied) {
            return;
        }
        startupApplied = true;
        const double defaults[] { 0.0, Arithmetic::getUnitValueForGraphicNote(60, midiRange()), 0.0, 0.5 };
        for (int index = 0; index < 4; ++index) {
            if ((accepted & (1u << index)) == 0) {
                authored.values[static_cast<size_t>(index)] = defaults[index];
            }
        }
        publishCoordinates();
    }
    publish(All);
}

bool CycleMorphDocument::accept(int index, double value, Subscription* origin, bool quietControl) {
    if (!juce::isPositiveAndBelow(index, 4) || !std::isfinite(value)) {
        return false;
    }
    {
        const juce::ScopedLock lock(gate);
        authored.values[static_cast<size_t>(index)] = juce::jlimit(0.0, 1.0, value);
        accepted |= 1u << index;
        if (index < 3) {
            coordinates[static_cast<size_t>(index)].store(float(authored.values[static_cast<size_t>(index)]),
                    std::memory_order_relaxed);
        }
    }
    publish(1u << index, origin, false, quietControl);
    return true;
}

bool CycleMorphDocument::setValue(int dimension, double value, Subscription* origin) {
    return accept(coordinateIndex(dimension), value, origin);
}

bool CycleMorphDocument::setPan(double value, Subscription* origin) {
    return accept(3, value, origin);
}

bool CycleMorphDocument::acceptControlValue(int dimension, double value, Subscription* origin) {
    return accept(dimension == panDimension ? 3 : coordinateIndex(dimension), value, origin, true);
}

std::optional<CycleMorphDocument::Snapshot> CycleMorphDocument::completeControlValue(
        int dimension, Subscription* origin) {
    const int index = dimension == panDimension ? 3 : coordinateIndex(dimension);
    if (!juce::isPositiveAndBelow(index, 4)) {
        return std::nullopt;
    }
    const auto completed = snapshot();
    dispatch({ completed, 1u << index, false, false }, origin);
    return completed;
}

void CycleMorphDocument::setDepth(int dimension, float depth, Subscription* origin) {
    {
        const juce::ScopedLock lock(gate);
        const auto index = static_cast<size_t>(coordinateIndex(dimension));
        authored.viewDepth.at(index) = depth;
        authored.insertDepth.at(index) = depth;
    }
    publish(Depths, origin);
}

void CycleMorphDocument::setViewDepth(int dimension, float depth, Subscription* origin) {
    {
        const juce::ScopedLock lock(gate);
        authored.viewDepth.at(static_cast<size_t>(coordinateIndex(dimension))) = depth;
    }
    publish(Depths, origin);
}

void CycleMorphDocument::setKeyValueForNote(int note) {
    setValue(Vertex::Red, Arithmetic::getUnitValueForGraphicNote(note, midiRange()));
}

bool CycleMorphDocument::setPrimaryDimension(int dimension, Subscription* origin) {
    {
        const juce::ScopedLock lock(gate);
        auto& axis = settings.getGlobalSetting(AppSettings::CurrentMorphAxis);
        if (axis == dimension) {
            return false;
        }
        axis = dimension;
    }
    publish(Policy, origin);
    return true;
}

void CycleMorphDocument::setLinked(int dimension, bool linked, Subscription* origin) {
    {
        const juce::ScopedLock lock(gate);
        settings.getGlobalSetting(links.at(static_cast<size_t>(coordinateIndex(dimension)))) = linked;
    }
    publish(Policy, origin);
}

void CycleMorphDocument::toggleLinked(int dimension, Subscription* origin) {
    setLinked(dimension, !snapshot().linking.at(static_cast<size_t>(coordinateIndex(dimension))), origin);
}

void CycleMorphDocument::setRangeEnabled(int dimension, bool enabled, Subscription* origin) {
    {
        const juce::ScopedLock lock(gate);
        settings.getGlobalSetting(ranges.at(static_cast<size_t>(coordinateIndex(dimension)))) = enabled;
    }
    publish(Policy, origin);
}

void CycleMorphDocument::toggleRangeEnabled(int dimension, Subscription* origin) {
    setRangeEnabled(dimension, !snapshot().rangeEnabled.at(static_cast<size_t>(coordinateIndex(dimension))), origin);
}

void CycleMorphDocument::deliverLivePosition(int dimension, float value) {
    if (dimension == Vertex::Blue) {
        modulation.route(value, ModulationService::ModWheel);
    }
}

void CycleMorphDocument::updateModPosition(int dimension, float value) {
    setValue(dimension, value);
    deliverLivePosition(dimension, value);
}

bool CycleMorphDocument::requiresGraphicGridRefresh(int dimension, int primaryAxis, int viewStage) {
    if (dimension == panDimension) {
        return viewStage >= ViewStages::PostEnvelopes;
    }
    return coordinateIndex(dimension) >= 0 && dimension != primaryAxis;
}

CycleMorphDocument::Snapshot CycleMorphDocument::snapshot() const {
    const juce::ScopedLock lock(gate);
    return snapshotLocked();
}

CycleMorphDocument::Snapshot CycleMorphDocument::snapshotLocked() const {
    Snapshot result;
    result.generation = publicationGeneration;
    result.values = authored.values;
    result.viewDepth = authored.viewDepth;
    result.insertDepth = authored.insertDepth;
    result.primaryAxis = settings.getGlobalSetting(AppSettings::CurrentMorphAxis);
    for (int index = 0; index < 3; ++index) {
        result.linking[static_cast<size_t>(index)] = settings.getGlobalSetting(links[index]);
        result.rangeEnabled[static_cast<size_t>(index)] = settings.getGlobalSetting(ranges[index]);
    }
    return result;
}

void CycleMorphDocument::publishCoordinates() {
    for (int index = 0; index < 3; ++index) {
        coordinates[static_cast<size_t>(index)].store(float(authored.values[static_cast<size_t>(index)]),
                std::memory_order_relaxed);
    }
}

void CycleMorphDocument::publish(unsigned touched, Subscription* origin, bool fromRestore, bool quietControl) {
    Change change;
    {
        const juce::ScopedLock lock(gate);
        ++publicationGeneration;
        change = { snapshotLocked(), touched, fromRestore, quietControl };
    }
    dispatch(change, origin);
}

void CycleMorphDocument::dispatch(const Change& change, Subscription* origin) {
    if (origin != nullptr && origin->owner.get() == this && origin->scheduler != nullptr) {
        origin->scheduler->post(Publication(*this, origin, change));
    } else {
        notify(change, origin);
    }
}

void CycleMorphDocument::notify(const Change& change, Subscription* origin) {
    auto* excluded = origin != nullptr && origin->owner.get() == this ? origin->listener : nullptr;
    listeners.callExcluding(excluded, &Listener::morphChanged, change);
}

CycleMorphDocument::Publication::Publication(CycleMorphDocument& owner, Subscription* origin, Change change) :
        owner  (&owner)
    ,   origin (origin)
    ,   change (std::move(change)) {
}

void CycleMorphDocument::Publication::deliver() const {
    if (auto* document = owner.get()) {
        document->notify(change, origin.get());
    }
}

CycleMorphDocument::Subscription::Subscription(
        CycleMorphDocument& owner, Listener& listener, PublicationScheduler* scheduler) :
        owner     (&owner)
    ,   listener  (&listener)
    ,   scheduler (scheduler) {
}

CycleMorphDocument::Subscription::~Subscription() {
    masterReference.clear();
    if (auto* source = owner.get()) {
        source->listeners.remove(listener);
    }
}

std::unique_ptr<CycleMorphDocument::Subscription> CycleMorphDocument::subscribe(
        Listener& listener, PublicationScheduler* scheduler) {
    jassert(!listeners.contains(&listener));
    auto subscription = std::unique_ptr<Subscription>(new Subscription(*this, listener, scheduler));
    listeners.add(&listener);
    return subscription;
}

void CycleMorphDocument::detach() {
    if (document != nullptr) {
        document->unbindSection(*this);
        document = nullptr;
    }
}

double CycleMorphDocument::commandValue(int dimension) const {
    const juce::ScopedLock lock(gate);
    return authored.values.at(static_cast<size_t>(coordinateIndex(dimension)));
}

double CycleMorphDocument::pan() const {
    const juce::ScopedLock lock(gate);
    return authored.values[3];
}

int CycleMorphDocument::getCurrentMidiKey() const {
    return Arithmetic::getGraphicNoteForValue(commandValue(Vertex::Red), midiRange());
}

int CycleMorphDocument::getPrimaryDimension() { return snapshot().primaryAxis; }
float CycleMorphDocument::getPrimaryViewDepth() const {
    const auto state = snapshot();
    const int index = coordinateIndex(state.primaryAxis);
    // Legacy codecs accept non-morph axes; their old uninitialized depth slot is not a value to preserve.
    return index >= 0 ? state.viewDepth[static_cast<size_t>(index)] : 0.f;
}

float CycleMorphDocument::getDepth(int dimension) {
    return snapshot().viewDepth.at(static_cast<size_t>(coordinateIndex(dimension)));
}

bool CycleMorphDocument::usesLineDepthFor(int dimension) {
    const int index = coordinateIndex(dimension);
    return index >= 0 && snapshot().rangeEnabled[static_cast<size_t>(index)] == 1;
}

float CycleMorphDocument::getValue(int dimension) {
    const int index = coordinateIndex(dimension);
    return index >= 0 ? coordinates[static_cast<size_t>(index)].load(std::memory_order_relaxed) : 0.f;
}

float CycleMorphDocument::getYellow() { return coordinates[0].load(std::memory_order_relaxed); }
float CycleMorphDocument::getRed() { return coordinates[1].load(std::memory_order_relaxed); }
float CycleMorphDocument::getBlue() { return coordinates[2].load(std::memory_order_relaxed); }
MorphPosition CycleMorphDocument::getMorphPosition() { return { getYellow(), getRed(), getBlue() }; }
MorphPosition CycleMorphDocument::getOffsetPosition(bool withDepths) { return snapshot().offset(withDepths); }

double CycleMorphDocument::Snapshot::value(int dimension) const {
    return values.at(static_cast<size_t>(coordinateIndex(dimension)));
}

bool CycleMorphDocument::Snapshot::primaryPositionChangedFrom(const Snapshot& previous) const {
    return primaryAxis == previous.primaryAxis && value(primaryAxis) != previous.value(previous.primaryAxis);
}

MorphPosition CycleMorphDocument::Snapshot::position() const {
    return { float(values[0]), float(values[1]), float(values[2]) };
}

MorphPosition CycleMorphDocument::Snapshot::offset(bool withDepths) const {
    MorphPosition result;
    // Assignment intentionally sets targets, not current/past. Multisample depends on this distinction.
    for (int index = 0; index < 3; ++index) {
        result[dimensions[index]] = rangeEnabled[static_cast<size_t>(index)] ? float(values[static_cast<size_t>(index)]) : 0.f;
        if (withDepths) {
            result.depthAt(dimensions[index]) = rangeEnabled[static_cast<size_t>(index)]
                    ? viewDepth[static_cast<size_t>(index)] : 1.f;
        }
    }
    return result;
}

int CycleMorphDocument::Snapshot::midiKey() const {
    return Arithmetic::getGraphicNoteForValue(value(Vertex::Red), midiRange());
}

juce::var CycleMorphDocument::Snapshot::writeJSON() const {
    auto json = PresetJson::object();
    json->setProperty("position", dimensionState(values));
    json->setProperty("pan", values[3]);
    json->setProperty("viewDepth", dimensionState(viewDepth));
    json->setProperty("insertDepth", dimensionState(insertDepth));
    json->setProperty("primaryAxis", primaryAxis);
    auto linkState = PresetJson::object();
    auto rangeState = PresetJson::object();
    for (int index = 0; index < 3; ++index) {
        linkState->setProperty(names[index], bool(linking[static_cast<size_t>(index)]));
        rangeState->setProperty(names[index], bool(rangeEnabled[static_cast<size_t>(index)]));
    }
    json->setProperty("linking", PresetJson::toVar(linkState));
    json->setProperty("rangeEnabled", PresetJson::toVar(rangeState));
    return PresetJson::toVar(json);
}

void CycleMorphDocument::Snapshot::writeXML(juce::XmlElement* element) const {
    auto* morph = element->createNewChildElement("MorphPanel");
    for (int index = 0; index < 3; ++index) {
        morph->setAttribute(names[index], values[static_cast<size_t>(index)]);
    }
    morph->setAttribute("pan", values[3]);
    for (int index = 0; index < 3; ++index) {
        morph->setAttribute(juce::String(names[index]) + "ViewDepth", viewDepth[static_cast<size_t>(index)]);
    }
    for (int index = 0; index < 3; ++index) {
        morph->setAttribute(juce::String(names[index]) + "InsertDepth", insertDepth[static_cast<size_t>(index)]);
    }
    morph->setAttribute("currentMorphAxis", primaryAxis);
    const char* linkNames[] { "linkYellow", "linkRed", "linkBlue" };
    const char* rangeNames[] { "useYellowDepth", "useRedDepth", "useBlueDepth" };
    for (int index = 0; index < 3; ++index) {
        morph->setAttribute(linkNames[index], linking[static_cast<size_t>(index)]);
    }
    for (int index = 0; index < 3; ++index) {
        morph->setAttribute(rangeNames[index], rangeEnabled[static_cast<size_t>(index)]);
    }
}

void CycleMorphDocument::restore(const Snapshot& restored) {
    {
        const juce::ScopedLock lock(gate);
        authored.values = restored.values;
        for (auto& value : authored.values) {
            value = juce::jlimit(0.0, 1.0, value);
        }
        authored.viewDepth = restored.viewDepth;
        authored.insertDepth = restored.insertDepth;
        accepted = Time | Red | Blue | Pan;
        settings.getGlobalSetting(AppSettings::CurrentMorphAxis) = restored.primaryAxis;
        for (int index = 0; index < 3; ++index) {
            settings.getGlobalSetting(links[index]) = restored.linking[static_cast<size_t>(index)];
            settings.getGlobalSetting(ranges[index]) = restored.rangeEnabled[static_cast<size_t>(index)];
        }
        publishCoordinates();
    }
    publish(All, nullptr, true);
}

bool CycleMorphDocument::readJSON(const juce::var& object) {
    if (PresetJson::getObject(object) == nullptr) {
        return false;
    }
    auto restored = snapshot();
    const auto position = PresetJson::property(object, "position");
    const auto view = PresetJson::property(object, "viewDepth");
    const auto insert = PresetJson::property(object, "insertDepth");
    const auto linkState = PresetJson::property(object, "linking");
    const auto rangeState = PresetJson::property(object, "rangeEnabled");
    for (int index = 0; index < 3; ++index) {
        const auto slot = static_cast<size_t>(index);
        const auto value = PresetJson::property(position, names[index]);
        // Explicit codec inputs retain the original float command boundary; missing inputs retain model doubles.
        if (!value.isVoid()) {
            restored.values[slot] = float(double(value));
        }
        restored.viewDepth[slot] = PresetJson::doubleProperty(view, names[index], restored.viewDepth[slot]);
        restored.insertDepth[slot] = PresetJson::doubleProperty(insert, names[index], restored.insertDepth[slot]);
        restored.linking[slot] = PresetJson::boolProperty(linkState, names[index], restored.linking[slot]);
        restored.rangeEnabled[slot] = PresetJson::boolProperty(rangeState, names[index], restored.rangeEnabled[slot]);
    }
    restored.values[3] = PresetJson::doubleProperty(object, "pan", restored.values[3]);
    restored.primaryAxis = PresetJson::intProperty(object, "primaryAxis", restored.primaryAxis);
    restore(restored);
    return true;
}

bool CycleMorphDocument::readXML(const juce::XmlElement* element) {
    auto* morph = element->getChildByName("MorphPanel");
    if (morph == nullptr) {
        morph = element->getChildByName("ModMapping");
    }
    if (morph == nullptr) {
        return false;
    }
    auto restored = snapshot();
    const char* linkNames[] { "linkYellow", "linkRed", "linkBlue" };
    const char* rangeNames[] { "useYellowDepth", "useRedDepth", "useBlueDepth" };
    for (int index = 0; index < 3; ++index) {
        const auto slot = static_cast<size_t>(index);
        if (morph->hasAttribute(names[index])) {
            restored.values[slot] = float(morph->getDoubleAttribute(names[index]));
        }
        restored.viewDepth[slot] = morph->getDoubleAttribute(juce::String(names[index]) + "ViewDepth", restored.viewDepth[slot]);
        restored.insertDepth[slot] = morph->getDoubleAttribute(juce::String(names[index]) + "InsertDepth", restored.insertDepth[slot]);
        // This historical guard applies to all six flags, not just Yellow linking.
        if (morph->hasAttribute("linkYellow")) {
            restored.linking[slot] = morph->getBoolAttribute(linkNames[index], restored.linking[slot]);
            restored.rangeEnabled[slot] = morph->getBoolAttribute(rangeNames[index], restored.rangeEnabled[slot]);
        }
    }
    restored.values[3] = morph->getDoubleAttribute("pan", restored.values[3]);
    restored.primaryAxis = morph->getIntAttribute("currentMorphAxis", restored.primaryAxis);
    restore(restored);
    return true;
}

juce::var CycleMorphDocument::writeJSON() const { return snapshot().writeJSON(); }
void CycleMorphDocument::writeXML(juce::XmlElement* element) const { snapshot().writeXML(element); }
