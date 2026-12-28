#include <exception>
#include <utility>

#include <Util/ScopedFunction.h>

#include "Document.h"
#include "PresetJson.h"
#include "Savable.h"
#include "../AppConstants.h"
#include "../SingletonRepo.h"
#include "../../UI/IConsole.h"
#include "../../Definitions.h"

namespace {

class CheckedOutput final : public OutputStream {
public:
    explicit CheckedOutput(OutputStream& output) : output(output) {}
    void flush() override { output.flush(); }
    int64 getPosition() override { return output.getPosition(); }
    bool setPosition(int64 position) override;
    bool write(const void* data, size_t size) override;
    bool succeeded() const { return !failed; }

private:
    OutputStream& output;
    bool failed {};
};

bool CheckedOutput::setPosition(int64 position) {
    const bool success = output.setPosition(position);
    failed |= !success;
    return success;
}

bool CheckedOutput::write(const void* data, size_t size) {
    const bool success = output.write(data, size);
    failed |= !success;
    return success;
}

}

Document::Document(SingletonRepo* repo) : SingletonAccessor(repo, "Document"), validator(nullptr) {
}

Identifier Document::getJsonSectionKey(Savable* savableItem) {
    auto* accessor = dynamic_cast<SingletonAccessor*>(savableItem);

    if (accessor == nullptr) {
        return {};
    }

    const String& name = accessor->getName();

    if (name == "MeshLibrary") {
        return "meshLibrary";
    }

    if (name == "OscControlPanel") {
        return "oscControls";
    }

    if (name == "EffectGuiRegistry") {
        return "effects";
    }

    if (name == "Settings") {
        return "settings";
    }

    if (name == "MainPanel") {
        return "mainPanel";
    }

    if (name == "ModulationService") {
        return "modMatrix";
    }

    if (name == "GuideCurveRuntime") {
        return "guideCurveProps";
    }

    if (name == "MorphPanel") {
        return "morphPanel";
    }

    if (name == "Multisample") {
        return "multisample";
    }

    return {};
}

Document::Section Document::defaultSection(Savable* source) {
    auto* accessor = dynamic_cast<SingletonAccessor*>(source);
    const String exportName = accessor != nullptr ? accessor->getName() : String();
    return { source, source, getJsonSectionKey(source), exportName };
}

void Document::registerSavable(Savable* toSave) {
    for (const auto& binding : sectionBindings) {
        if (binding.slot == toSave) {
            savableItems.add(binding);
            return;
        }
    }
    savableItems.add(defaultSection(toSave));
}

void Document::bindSection(Savable& slot, Savable& source, const Identifier& key, const String& exportName) {
    for (int index = sectionBindings.size() - 1; index >= 0; --index) {
        if (sectionBindings[index].slot == &slot) {
            sectionBindings.remove(index);
        }
    }
    const Section binding { &slot, &source, key, exportName };
    sectionBindings.add(binding);
    for (auto& item : savableItems) {
        if (item.slot == &slot) {
            item = binding;
        }
    }
}

void Document::unbindSection(Savable& slot) {
    for (int index = sectionBindings.size() - 1; index >= 0; --index) {
        if (sectionBindings[index].slot != &slot) {
            continue;
        }
        const bool selfBound = sectionBindings[index].source == &slot;
        for (int item = savableItems.size() - 1; item >= 0; --item) {
            if (savableItems[item].slot != &slot) {
                continue;
            }
            if (selfBound) {
                savableItems.remove(item);
            } else {
                savableItems.getReference(item) = defaultSection(&slot);
            }
        }
        sectionBindings.remove(index);
    }
}

var Document::createJsonRoot(DocumentDetails& details, const Array<Section>& sections) {
    auto root = PresetJson::object();
    auto preset = PresetJson::object();

    root->setProperty("format", "amaranth-preset");
    root->setProperty("schemaVersion", 2);
    preset->setProperty("details", details.writeJSON());

    for (const auto& section : sections) {
        if (section.key.isNull()) {
            continue;
        }

        var sectionJson = section.source->writeJSON();
        if (!sectionJson.isVoid()) {
            preset->setProperty(section.key, sectionJson);
        }
    }

    root->setProperty("preset", PresetJson::toVar(preset));
    return PresetJson::toVar(root);
}

bool Document::applyJsonRoot(const var& root) {
    var preset = PresetJson::property(root, "preset");

    if (var detailsJson = PresetJson::property(preset, "details"); !detailsJson.isVoid()) {
        (void) details.readJSON(detailsJson);
    }

    for (const auto& section : savableItems) {
        if (section.key.isNull()) {
            continue;
        }

        var sectionJson = PresetJson::property(preset, section.key);
        if (!sectionJson.isVoid()) {
            (void) section.source->readJSON(sectionJson);
        } else {
            section.source->readMissingJSON();
        }
    }

    return true;
}

var Document::exportSavableJSON(const String& savableName) const {
    for (const auto& section : savableItems) {
        if (section.exportName != savableName) {
            continue;
        }

        var json = section.source->writeJSON();

        if (!json.isVoid()) {
            return json;
        }

        std::unique_ptr<XmlElement> xml(new XmlElement(savableName));
        section.source->writeXML(xml.get());

        auto fallback = PresetJson::object();
        fallback->setProperty("xml", xml->toString());
        return PresetJson::toVar(fallback);
    }

    return {};
}

var Document::exportPresetJSON() {
    return createJsonRoot(details, savableItems);
}

bool Document::open(const String& filename) {
    File file(filename);

    info("opening " << file.getFileName() << "\n");

    if (!file.existsAsFile()) {
        info("file " << filename << " does not exist\n");
        return false;
    }

    std::unique_ptr<InputStream> stream(file.createInputStream());
    return open(stream.get(), file);
}

var Document::readPresetJSON(const String& filename, int magicValue) {
    return PresetFileReader::read(filename, magicValue);
}

bool Document::validate() {
    if (validator == nullptr) {
        return true;
    }

    if (validator->isDemoMode()) {
        showConsoleMsg("Saving presets is disabled in this demo");
        return false;
    }

    return true;
}

void Document::save(const String& filename) {
    const auto result = saveToFile(File(filename), details);
    if (!result) {
        showConsoleMsg(result.error);
    }
}

void Document::save(OutputStream* outStream) {
    if (!validate()) {
        return;
    }

    if (outStream == nullptr) {
        showConsoleMsg("Problem saving preset");
        return;
    }

    DocumentDetails proposed(details);
    if (!writeChecked(*outStream, proposed)) {
        showConsoleMsg("Problem saving preset");
    }
}

bool Document::writeChecked(OutputStream& stream, DocumentDetails& proposedDetails) {
    CheckedOutput checked(stream);
    if (!saveHeader(&checked, proposedDetails, getConstant(DocMagicCode))) {
        return false;
    }
    String docString = JSON::toString(createJsonRoot(proposedDetails, savableItems), true);
    CharPointer_UTF8 utf8Data = docString.toUTF8();
    bool written {};
    {
        GZIPCompressorOutputStream gzipStream(checked, 5);
        written = gzipStream.write(utf8Data, utf8Data.sizeInBytes());
        gzipStream.flush();
    }
    return written && checked.succeeded();
}

Document::StagedSave Document::stageSave(const File& file, const DocumentDetails& proposedDetails) {
    StagedSave staged { { SaveResult::Status::Rejected, {}, file }, {}, proposedDetails, captureFileContext() };
    if (!validate()) {
        staged.result.error = "Saving presets is disabled in this demo";
        return staged;
    }
    if (file == File() || loadingDepth != 0) {
        staged.result.error = "No current preset is available to save";
        return staged;
    }
    staged.details.setFilename(file.getFullPathName());
    staged.temporary = std::make_unique<TemporaryFile>(file);
    // Each write must report its own result; JUCE's buffered flush has no result.
    auto output = staged.temporary->getFile().createOutputStream(0);
    if (output == nullptr || !output->openedOk()) {
        staged.result = { SaveResult::Status::CreateFailed, "Problem creating preset file", file };
        return staged;
    }
    bool written {};
    try {
        written = writeChecked(*output, staged.details);
    } catch (const std::exception& error) {
        staged.result = { SaveResult::Status::WriteFailed, String("Problem saving preset: ") + error.what(), file };
        return staged;
    }
    output->flush();
    if (!written || output->getStatus().failed()) {
        staged.result = { SaveResult::Status::WriteFailed, "Problem writing preset file", file };
        return staged;
    }
    output.reset();
    staged.result.status = SaveResult::Status::Prepared;
    return staged;
}

Document::SaveResult Document::commitSave(StagedSave&& staged) {
    auto input = std::move(staged);
    if (input.result.status != SaveResult::Status::Prepared || input.temporary == nullptr) {
        return input.result;
    }
    if (!isCurrentFileContext(input.context)) {
        return { SaveResult::Status::Stale, "The current preset changed before saving", input.result.file };
    }
    if (!input.temporary->overwriteTargetFileWithTemporary()) {
        return { SaveResult::Status::ReplaceFailed, "Problem replacing preset file", input.result.file };
    }
    applyReaderDetails(input.details);
    acceptedFile = input.result.file;
    ++fileIdentity;
    return { SaveResult::Status::Saved, {}, acceptedFile };
}

Document::SaveResult Document::saveToFile(const File& file, const DocumentDetails& proposedDetails) {
    return commitSave(stageSave(file, proposedDetails));
}

bool Document::isCurrentFileContext(const FileContext& context) const {
    return loadingDepth == 0 && context.identity == fileIdentity && context.file == acceptedFile;
}

#ifdef JUCE_DEBUG
String Document::getPresetString() {
    return JSON::toString(createJsonRoot(details, savableItems), true);
}
#endif

bool Document::open(InputStream* stream) {
    return open(stream, {});
}

bool Document::open(InputStream* stream, const File& sourceFile) {
    DocumentDetails readerDetails(details);
    var jsonRoot = readPresetJSON(stream, readerDetails, getConstant(DocMagicCode));
    var preset = PresetJson::property(jsonRoot, "preset");

    if (PresetJson::getObject(jsonRoot) == nullptr || PresetJson::getObject(preset) == nullptr) {
        return false;
    }

    return applyInput(jsonRoot, readerDetails, sourceFile);
}

bool Document::applyDecoded(PresetFileReader::DecodedPreset&& decoded) {
    if (decoded.details == nullptr) {
        return false;
    }

    auto input = std::move(decoded);
    return applyInput(input.root(), *input.details, input.sourceFile);
}

bool Document::applyInput(const var& root, DocumentDetails& readerDetails, const File& sourceFile) {
    ++fileIdentity;
    ++loadingDepth;
    acceptedFile = File();
    applyReaderDetails(readerDetails);
    const ScopedLambda loadToggle(
        [this] { listeners.call(&Listener::documentAboutToLoad); },
        [this] {
            --loadingDepth;
            listeners.call(&Listener::documentHasLoaded);
        }
    );
    const bool accepted = applyJsonRoot(root);
    if (accepted) {
        acceptedFile = sourceFile;
    }
    return accepted;
}

void Document::applyReaderDetails(DocumentDetails& readerDetails) {
    details = readerDetails;
    // DocumentDetails assignment omits these non-persisted flags.
    details.getSuppressDateFlag() = readerDetails.getSuppressDateFlag();
    details.getSuppressRevFlag() = readerDetails.getSuppressRevFlag();
}

var Document::readPresetJSON(InputStream* stream, DocumentDetails& details, int magicValue) {
    return PresetFileReader::read(stream, details, magicValue);
}

bool Document::saveHeaderValidated(DocumentDetails& updatedDetails) {
    if (!validate()) {
        return false;
    }

    File file(updatedDetails.getFilename());
    std::unique_ptr out(file.createOutputStream());

    return saveHeader(out.get(), updatedDetails, getConstant(DocMagicCode), true, true);
}
