#pragma once

#include <array>
#include <memory>

#include <App/Doc/ParameterValueCodec.h>
#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>

class Document;
class SynthAudioSource;

class CycleOscillatorDocument :
        public SingletonAccessor
    ,   public Savable {
public:
    enum Parameter { Volume, Octave, Speed, numParameters };
    enum class DisplayDelivery { Queued, Immediate };

    class Snapshot final : public ParameterValueCodec::Values {
    public:
        int parameterCount() const override;
        double parameterValue(int index) const override;
        double commandValue(int index) const;
        juce::var writeJSON() const;
        void writeXML(juce::XmlElement* element) const;

    private:
        friend class CycleOscillatorDocument;
        unsigned appliedMask {};
        std::array<double, numParameters> commands { 0.5, 0.5, 0.5 };
    };

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void oscillatorChanged(unsigned touched, DisplayDelivery delivery) = 0;
    };

    // The projection owns this value source. It remains safe after owner-first teardown.
    class Subscription final : public ParameterValueCodec::Values {
    public:
        ~Subscription() override;
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;
        int parameterCount() const override;
        double parameterValue(int index) const override;

    private:
        friend class CycleOscillatorDocument;
        Subscription(CycleOscillatorDocument& owner, Listener& listener);
        juce::WeakReference<CycleOscillatorDocument> owner;
        Listener* listener;
    };

    CycleOscillatorDocument(SingletonRepo* repo, Document& document, SynthAudioSource& source);
    ~CycleOscillatorDocument() override;

    void init() override;
    void applyStartupDefaults();
    // Delivery applies to peers; the originating subscription manages its own display timing.
    bool setParameter(int index, double value, DisplayDelivery delivery = DisplayDelivery::Queued,
                      const Subscription* origin = nullptr);
    void setLengthInSeconds(float seconds);
    Snapshot snapshot() const;
    double commandValue(int index) const;
    double normalizedValue(int index) const;
    static float scaleOctave(float value);

    // Commands, subscriptions and teardown share the serialized control lifecycle, not audio callbacks.
    std::unique_ptr<Subscription> subscribe(Listener& listener);
    void detach();

    void writeXML(juce::XmlElement* element) const override;
    bool readXML(const juce::XmlElement* element) override;
    juce::var writeJSON() const override;
    bool readJSON(const juce::var& value) override;

private:
    class RestoreTarget;
    bool applyParameter(int index, double value);
    void notify(unsigned touched, DisplayDelivery delivery, const Subscription* origin = nullptr);

    bool startupApplied {};
    Snapshot state;
    Document* document;
    SynthAudioSource& source;
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_WEAK_REFERENCEABLE(CycleOscillatorDocument)
};
