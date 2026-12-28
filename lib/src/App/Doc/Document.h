#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "DocumentDetails.h"
#include "PresetMigrator.h"
#include "PresetFileReader.h"
#include "../SingletonAccessor.h"
#include "../IValidator.h"
#include "JuceHeader.h"

class Document : public SingletonAccessor {
public:
    static const int headerSizeBytes = PresetFileReader::headerSizeBytes;

    struct FileContext {
        std::uint64_t identity {};
        File file;
    };

    struct SaveResult {
        enum class Status { Prepared, Saved, Rejected, CreateFailed, WriteFailed, ReplaceFailed, Stale };
        Status status { Status::Rejected };
        String error;
        File file;
        explicit operator bool() const { return status == Status::Saved; }
    };

    struct StagedSave {
        SaveResult result;
        std::unique_ptr<TemporaryFile> temporary;
        DocumentDetails details;
        FileContext context;
    };

    class Listener {
    public:
        virtual ~Listener() = default;

        virtual void documentAboutToLoad() = 0;
        virtual void documentHasLoaded()   = 0;
    };

    explicit Document(SingletonRepo* repo);

    static var readPresetJSON(const String& filename, int magicValue);

    bool open(const String& filename);
    bool open(InputStream* stream);
    // Consumes normalized input after caller-owned domain admission, not a rollback boundary.
    bool applyDecoded(PresetFileReader::DecodedPreset&& decoded);
    bool saveHeaderValidated(DocumentDetails& updatedDetails);

    void save(const String& filename);
    void save(OutputStream* outStream);
    StagedSave stageSave(const File& file, const DocumentDetails& proposedDetails);
    SaveResult commitSave(StagedSave&& staged);
    SaveResult saveToFile(const File& file, const DocumentDetails& proposedDetails);
    const File& currentFile() const { return acceptedFile; }
    FileContext captureFileContext() const { return { fileIdentity, acceptedFile }; }
    bool isCurrentFileContext(const FileContext& context) const;

  #ifdef JUCE_DEBUG
    String getPresetString();
  #endif

    void addListener(Listener* listener)        { listeners.add(listener);      }
    void removeListener(Listener* listener)     { listeners.remove(listener);   }
    void registerSavable(Savable* toSave);
    // Replace a registration source without moving its ordered slot or export identity.
    void bindSection(Savable& slot, Savable& source, const Identifier& key, const String& exportName);
    void unbindSection(Savable& slot);
    void setValidator(IValidator* validator)    { this->validator = validator;  }
    var exportSavableJSON(const String& savableName) const;
    var exportPresetJSON();

    static bool readHeader(InputStream* stream, DocumentDetails& deets, int magicValue) {
        return PresetFileReader::readHeader(stream, deets, magicValue);
    }

    static bool saveHeader(OutputStream* stream,
                           DocumentDetails& updatedDetails,
                           int magicValue,
                           bool preserveRevision = false,
                           bool preserveDate = false) {
        if (stream == nullptr) {
            return false;
        }
        const String& filename = updatedDetails.getFilename();

        File file(filename);
        if (preserveRevision || preserveDate) {
            if (!file.existsAsFile()) {
                jassertfalse;
                return false;
            }

            std::unique_ptr<InputStream> in(file.createInputStream());
            if (in == nullptr) {
                return false;
            }
            int firstByte = in->readInt();
            if (firstByte != magicValue) {
                return false;
            }
        }

        ScopedValueSetter revisionSuppressor(updatedDetails.getSuppressRevFlag(), ! preserveRevision, false);
        ScopedValueSetter dateSuppressor(updatedDetails.getSuppressDateFlag(),  ! preserveDate,     false);
        std::unique_ptr<XmlElement> detailsElem(new XmlElement("PresetDetails"));

        updatedDetails.writeXML(detailsElem.get());

        String detailsString = detailsElem->toString();
        int deetsSize = detailsString.getNumBytesAsUTF8() + 1;
        if (deetsSize > headerSizeBytes - 8 || !stream->setPosition(0)
                || !stream->writeInt(magicValue) || !stream->writeInt(deetsSize)
                || !stream->writeString(detailsString)) {
            return false;
        }
        return stream->writeRepeatedByte(0, headerSizeBytes - 8 - deetsSize)
                && stream->getPosition() == headerSizeBytes;
    }

    DocumentDetails& getDetails()       { return details; }
    virtual String getHeaderString()    { return {}; }
    const String& getDocumentName()     { return details.getName(); }
    double getVersionValue()            { return details.getProductVersion(); }

protected:
    struct Section {
        Savable* slot;
        Savable* source;
        Identifier key;
        String exportName;
    };

    static Identifier getJsonSectionKey(Savable* savableItem);
    static Section defaultSection(Savable* source);
    static var createJsonRoot(DocumentDetails& details, const Array<Section>& sections);
    static var readPresetJSON(InputStream* stream, DocumentDetails& details, int magicValue);
    void applyReaderDetails(DocumentDetails& readerDetails);
    bool applyJsonRoot(const var& root);
    bool applyInput(const var& root, DocumentDetails& readerDetails, const File& sourceFile);
    bool open(InputStream* stream, const File& sourceFile);
    bool writeChecked(OutputStream& stream, DocumentDetails& proposedDetails);
    bool validate();

    DocumentDetails details;
    ListenerList<Listener> listeners;

    IValidator* validator;
    Array<Section> savableItems;
    Array<Section> sectionBindings;
    File acceptedFile;
    std::uint64_t fileIdentity { 1 };
    int loadingDepth {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(Document)
    JUCE_LEAK_DETECTOR(Document);
};
