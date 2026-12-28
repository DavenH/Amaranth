#include <App/MeshLibrary.h>

#include "CycleMeshDocument.h"

CycleMeshDocument::LibrarySection::LibrarySection(MeshLibrary& library) : library(library) {
}

void CycleMeshDocument::LibrarySection::writeXML(juce::XmlElement* element) const {
    library.writeXML(element);
}

bool CycleMeshDocument::LibrarySection::readXML(const juce::XmlElement* element) {
    return library.readXML(element);
}

juce::var CycleMeshDocument::LibrarySection::writeJSON() const {
    return library.writeJSON();
}

bool CycleMeshDocument::LibrarySection::readJSON(const juce::var& value) {
    return library.readJSON(value);
}

CycleMeshDocument::CycleMeshDocument(
        SingletonRepo* repo, MeshLibrary& library, Document& document, int& currentGroup) :
        SingletonAccessor(repo, "CycleMeshDocument")
    ,   library      (library)
    ,   document     (&document)
    ,   currentGroup (currentGroup)
    ,   baseSection  (library) {
    document.bindSection(library, baseSection, "meshLibrary", "MeshLibrary");
    document.bindSection(*this, *this, "envelopeProps", "Envelope2D");
}

CycleMeshDocument::~CycleMeshDocument() {
    masterReference.clear();
    detach();
}

void CycleMeshDocument::attach() {
    if (document != nullptr && !attached) {
        document->addListener(this);
        attached = true;
    }
}

void CycleMeshDocument::detach() {
    if (document != nullptr) {
        if (attached) {
            document->removeListener(this);
        }
        document->unbindSection(library);
        document->unbindSection(*this);
        document = nullptr;
        attached = false;
        loading = false;
        pendingCompletion = false;
    }
}

CycleMeshDocument::Subscription::Subscription(CycleMeshDocument& owner, Listener& listener) :
        owner    (&owner)
    ,   listener (&listener) {
}

CycleMeshDocument::Subscription::~Subscription() {
    if (auto* source = owner.get()) {
        source->listeners.remove(listener);
    }
}

std::unique_ptr<CycleMeshDocument::Subscription> CycleMeshDocument::subscribe(Listener& listener) {
    jassert(!listeners.contains(&listener));
    auto subscription = std::unique_ptr<Subscription>(new Subscription(*this, listener));
    listeners.add(&listener);
    return subscription;
}

void CycleMeshDocument::writeXML(juce::XmlElement* element) const {
    EnvelopeDocumentCodec::writeXML(library, groupIds, currentGroup, *element);
}

bool CycleMeshDocument::readXML(const juce::XmlElement* element) {
    const bool restored = EnvelopeDocumentCodec::readXML(library, groupIds, currentGroup, *element);
    if (restored) {
        finishSectionRead();
    }
    return restored;
}

juce::var CycleMeshDocument::writeJSON() const {
    return EnvelopeDocumentCodec::writeJSON(library, groupIds, currentGroup);
}

bool CycleMeshDocument::readJSON(const juce::var& value) {
    const bool restored = EnvelopeDocumentCodec::readJSON(library, groupIds, currentGroup, value);
    if (restored) {
        finishSectionRead();
    }
    return restored;
}

void CycleMeshDocument::readMissingJSON() {
    finishSectionRead();
}

void CycleMeshDocument::finishSectionRead() {
    if (loading) {
        pendingCompletion = true;
        return;
    }
    listeners.call(&Listener::envelopesRestored);
}

void CycleMeshDocument::documentAboutToLoad() {
    loading = true;
    pendingCompletion = false;
}

void CycleMeshDocument::documentHasLoaded() {
    loading = false;
    if (pendingCompletion) {
        pendingCompletion = false;
        listeners.call(&Listener::envelopesRestored);
    }
}
