#include <utility>

#include "PresetFileReader.h"

#include "DocumentDetails.h"
#include "PresetJson.h"
#include "PresetMigrator.h"

namespace {
    std::optional<String> readBrowserText(InputStream& stream, const std::function<bool()>& cancelled) {
        MemoryOutputStream output;
        char buffer[16384];

        for (;;) {
            if (cancelled && cancelled()) {
                return std::nullopt;
            }

            const int bytesRead = stream.read(buffer, sizeof(buffer));

            if (bytesRead <= 0) {
                break;
            }

            output.write(buffer, static_cast<size_t>(bytesRead));
        }

        // Like InputStream::readEntireStreamAsString, decode after collecting all bytes
        // so BOMs and multibyte characters spanning read boundaries retain their meaning.
        return output.toString().trimStart();
    }

    var readArchivedPresetJSON(const File& file, DocumentDetails& details) {
        ZipFile archive(file);
        std::unique_ptr<XmlElement> presetElement;

        for (int index = 0; index < archive.getNumEntries(); ++index) {
            const auto* entry = archive.getEntry(index);
            if (entry == nullptr) {
                continue;
            }

            std::unique_ptr<InputStream> stream(archive.createStreamForEntry(index));
            if (stream == nullptr) {
                continue;
            }

            XmlDocument document(stream->readEntireStreamAsString());
            std::unique_ptr<XmlElement> element(document.getDocumentElement());
            if (element == nullptr) {
                continue;
            }

            if (entry->filename.endsWithIgnoreCase(".details")) {
                (void) details.readXML(element.get());
            } else if (entry->filename.endsWithIgnoreCase(".preset")) {
                presetElement = std::move(element);
            }
        }

        return presetElement == nullptr
                ? var()
                : PresetMigrator::migrateXmlToCurrentJson(presetElement.get(), details);
    }

    var readPresetJSON(const String& filename, DocumentDetails& details, int magicValue) {
        File file(filename);

        if (!file.existsAsFile()) {
            return {};
        }

        ZipFile archive(file);
        if (archive.getNumEntries() > 0) {
            return readArchivedPresetJSON(file, details);
        }

        std::unique_ptr<InputStream> stream(file.createInputStream());
        return PresetFileReader::read(stream.get(), details, magicValue);
    }

    bool isNormalizedPreset(const var& root) {
        const auto format = PresetJson::property(root, "format");
        const auto version = PresetJson::property(root, "schemaVersion");
        const bool numericVersion = version.isInt() || version.isInt64() || version.isDouble();

        return PresetJson::getObject(root) != nullptr
                && format.isString() && format.toString() == "amaranth-preset"
                && numericVersion && double(version) == 2.0
                && PresetJson::getObject(PresetJson::property(root, "preset")) != nullptr;
    }
}

PresetFileReader::DecodedPreset::DecodedPreset(var&& root, std::unique_ptr<DocumentDetails> details, File sourceFile) :
        jsonRoot   (std::move(root))
    ,   details    (std::move(details))
    ,   sourceFile (std::move(sourceFile)) {
}

PresetFileReader::DecodedPreset::~DecodedPreset() = default;
PresetFileReader::DecodedPreset::DecodedPreset(DecodedPreset&&) noexcept = default;
PresetFileReader::DecodedPreset& PresetFileReader::DecodedPreset::operator=(DecodedPreset&&) noexcept = default;

std::optional<PresetFileReader::DecodedPreset> PresetFileReader::readDetached(
        const String& filename, const DocumentDetails& fallback, int magicValue) {
    auto details = std::make_unique<DocumentDetails>(fallback);
    auto root = readPresetJSON(filename, *details, magicValue);

    if (!isNormalizedPreset(root)) {
        return std::nullopt;
    }

    return DecodedPreset(std::move(root), std::move(details), File(filename));
}

std::optional<PresetFileReader::DecodedPreset> PresetFileReader::readDetached(
        InputStream* stream, const DocumentDetails& fallback, int magicValue) {
    auto details = std::make_unique<DocumentDetails>(fallback);
    auto root = read(stream, *details, magicValue);

    if (!isNormalizedPreset(root)) {
        return std::nullopt;
    }

    return DecodedPreset(std::move(root), std::move(details));
}

var PresetFileReader::read(const String& filename, int magicValue) {
    DocumentDetails details;
    return readPresetJSON(filename, details, magicValue);
}

var PresetFileReader::read(InputStream* stream, DocumentDetails& details, int magicValue) {
    if (stream == nullptr) {
        return {};
    }

    // stream can have additional header info
    // from plugin's config settings
    int64 startPosition = stream->getPosition();
    bool hasHeader = readHeader(stream, details, magicValue);

    if (hasHeader) {
        stream->setPosition(startPosition + (int64) headerSizeBytes);
    } else {
        stream->setPosition(startPosition);
    }

    GZIPDecompressorInputStream decompStream(stream, false);
    String presetDocString(decompStream.readEntireStreamAsString());
    String trimmed = presetDocString.trimStart();
    var jsonRoot;

    if (trimmed.startsWithChar('{')) {
        jsonRoot = JSON::parse(trimmed);
    } else {
        XmlDocument presetDoc(presetDocString);
        std::unique_ptr<XmlElement> topelem(presetDoc.getDocumentElement());

        if (topelem == nullptr) {
            return false;
        }

        jsonRoot = PresetMigrator::migrateXmlToCurrentJson(topelem.get(), details);
    }

    return jsonRoot;
}

bool PresetFileReader::readDetails(
        const File& file, DocumentDetails& details, int magicValue,
        const std::function<bool()>& cancelled) {
    if (cancelled && cancelled()) {
        return false;
    }

    std::unique_ptr<InputStream> stream(file.createInputStream());

    if (stream == nullptr) {
        return false;
    }

    if (readHeader(stream.get(), details, magicValue)) {
        return !(cancelled && cancelled());
    }

    stream->setPosition(0);
    GZIPDecompressorInputStream decompressor(stream.get(), false);
    const auto text = readBrowserText(decompressor, cancelled);

    if (!text.has_value() || !text->startsWithChar('{')) {
        return false;
    }

    const auto root = JSON::parse(*text);
    const auto preset = PresetJson::property(root, "preset");
    const auto detailsJson = PresetJson::property(preset, "details");
    return !(cancelled && cancelled()) && details.readJSON(detailsJson);
}

bool PresetFileReader::readHeader(InputStream* stream, DocumentDetails& deets, int magicValue) {
    if (stream == nullptr) {
        return false;
    }

    int code = stream->readInt();

    if (code == magicValue) {
        int deetsSize = stream->readInt();
        jassert(deetsSize > 0 && deetsSize <= headerSizeBytes - 8);

        String detailsString(stream->readString());
        XmlDocument deetsDoc(detailsString);
        std::unique_ptr deetsElem(deetsDoc.getDocumentElement());

        jassert(deetsDoc.getLastParseError().isEmpty());
        jassert(deetsElem != nullptr);

        if (deetsElem == nullptr) {
            return false;
        }

        stream->setPosition(headerSizeBytes);

        deets.readXML(deetsElem.get());
        return true;
    }

    return false;
}
