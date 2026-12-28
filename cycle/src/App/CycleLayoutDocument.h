#pragma once

#include <cstdint>
#include <memory>

#include <App/Doc/Document.h>
#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>
#include <UI/Layout/CycleLayout.h>

// Original persisted MainPanel ratios. Tabs, viewport geometry and drag gesture
// capture stay in their hosts; this owner never prepares graphics or edits history.
class CycleLayoutDocument final :
        public SingletonAccessor
    ,   public Savable
    ,   private Document::Listener {
public:
    struct Change {
        CycleLayout::Ratios ratios;
        CycleLayout::Dragger dragger { CycleLayout::Dragger::Count };
        bool fromRestore {};
        // Notification ordering only, never persisted or a concurrency token.
        std::uint64_t generation {};
    };

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void layoutRatiosChanged(const Change& change) = 0;
    };

    class Subscription final {
    public:
        ~Subscription();
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;

    private:
        friend class CycleLayoutDocument;
        Subscription(CycleLayoutDocument& owner, Listener& listener);
        juce::WeakReference<CycleLayoutDocument> owner;
        Listener* listener;
    };

    CycleLayoutDocument(SingletonRepo* repo, Document& document);
    ~CycleLayoutDocument() override;
    void detach();

    // Serialized control-thread facts. Nine floats form the complete persisted
    // state; a live update touches one member and publishes one fixed-size value.
    CycleLayout::Ratios ratios() const { return current; }
    bool setPortion(CycleLayout::Dragger dragger, float portion);
    std::unique_ptr<Subscription> subscribe(Listener& listener);

    void writeXML(juce::XmlElement* element) const override;
    bool readXML(const juce::XmlElement* element) override;
    juce::var writeJSON() const override;
    bool readJSON(const juce::var& object) override;

private:
    void documentAboutToLoad() override;
    void documentHasLoaded() override;
    void restore(const CycleLayout::Ratios& ratios);
    void publish(CycleLayout::Dragger dragger, bool fromRestore);

    Document* document;
    CycleLayout::Ratios current;
    juce::ListenerList<Listener> listeners;
    std::uint64_t generation {};
    bool loading {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(CycleLayoutDocument)
};
