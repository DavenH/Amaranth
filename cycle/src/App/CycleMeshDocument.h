#pragma once

#include <memory>

#include <App/Doc/Document.h>
#include <App/Doc/EnvelopeDocumentCodec.h>
#include <App/Doc/Savable.h>
#include <App/SingletonAccessor.h>

#include "CycleLayerGroups.h"

class MeshLibrary;

class CycleMeshDocument :
        public SingletonAccessor
    ,   public Savable
    ,   public Document::Listener {
public:
    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void envelopesRestored() = 0;
    };

    class Subscription {
    public:
        ~Subscription();
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;

    private:
        friend class CycleMeshDocument;
        Subscription(CycleMeshDocument& owner, Listener& listener);
        juce::WeakReference<CycleMeshDocument> owner;
        Listener* listener;
    };

    static constexpr EnvelopeDocumentCodec::GroupIds groupIds {
        LayerGroups::GroupVolume, LayerGroups::GroupPitch,
        LayerGroups::GroupScratch, LayerGroups::GroupWavePitch
    };

    CycleMeshDocument(SingletonRepo* repo, MeshLibrary& library, Document& document, int& currentGroup);
    ~CycleMeshDocument() override;

    // Attach after guide and modulation document observers, before any preset load.
    void attach();
    // Detach before deleting document/model collaborators; keep alive through consumer teardown.
    void detach();
    std::unique_ptr<Subscription> subscribe(Listener& listener);

    // This endpoint occupies the original Envelope2D slot. The base endpoint
    // replaces the original MeshLibrary registration without moving that slot.
    void writeXML(juce::XmlElement* element) const override;
    bool readXML(const juce::XmlElement* element) override;
    juce::var writeJSON() const override;
    bool readJSON(const juce::var& value) override;
    void readMissingJSON() override;
    void documentAboutToLoad() override;
    void documentHasLoaded() override;

private:
    class LibrarySection : public Savable {
    public:
        explicit LibrarySection(MeshLibrary& library);
        void writeXML(juce::XmlElement* element) const override;
        bool readXML(const juce::XmlElement* element) override;
        juce::var writeJSON() const override;
        bool readJSON(const juce::var& value) override;

    private:
        MeshLibrary& library;
    };

    void finishSectionRead();

    bool attached {};
    bool loading {};
    bool pendingCompletion {};
    MeshLibrary& library;
    Document* document;
    int& currentGroup;
    LibrarySection baseSection;
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_WEAK_REFERENCEABLE(CycleMeshDocument)
};
