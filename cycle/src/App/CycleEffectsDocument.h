#pragma once

#include <memory>

#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>

class Document;
class Effect;
class EffectParameterState;
class IrModeller;
class Unison;
class Waveshaper;
class CycDelay;
class ReverbEffect;
class Equalizer;

class CycleEffectsDocument :
        public SingletonAccessor
    ,   public Savable {
public:
    enum class Format { JSON, XML };

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void effectRestored(const Effect* effect, Format format, bool accepted) = 0;
    };

    class Subscription {
    public:
        ~Subscription();
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;

    private:
        friend class CycleEffectsDocument;
        Subscription(CycleEffectsDocument& owner, Listener& listener);
        juce::WeakReference<CycleEffectsDocument> owner;
        Listener* listener;
    };

    CycleEffectsDocument(SingletonRepo* repo, Document& document, juce::CriticalSection& audioLock,
                         IrModeller& ir, Unison& unison, Waveshaper& waveshaper,
                         CycDelay& delay, ReverbEffect& reverb, Equalizer& equalizer);
    ~CycleEffectsDocument() override;

    // Collaborators outlive this endpoint. Detach before repository/document teardown.
    void detach();
    // Restore, notification, subscription and teardown share the serialized control lifecycle.
    std::unique_ptr<Subscription> subscribe(Listener& listener);

    void writeXML(juce::XmlElement* element) const override;
    bool readXML(const juce::XmlElement* element) override;
    juce::var writeJSON() const override;
    bool readJSON(const juce::var& value) override;

private:
    bool finishRead(const Effect& effect, Format format, bool accepted);
    bool readDirectXML(const Effect& effect, EffectParameterState& state, const juce::XmlElement* registry);
    bool readDirectJSON(const Effect& effect, EffectParameterState& state, const juce::var& value);

    Document* document;
    juce::CriticalSection& audioLock;
    IrModeller& ir;
    Unison& unison;
    Waveshaper& waveshaper;
    CycDelay& delay;
    ReverbEffect& reverb;
    Equalizer& equalizer;
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_WEAK_REFERENCEABLE(CycleEffectsDocument)
};
