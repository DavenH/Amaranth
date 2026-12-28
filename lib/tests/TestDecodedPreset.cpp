#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "../src/App/AppConstants.h"
#include "../src/App/Doc/Document.h"
#include "../src/App/Doc/PresetJson.h"
#include "../src/App/SingletonRepo.h"

namespace {
    using DecodedPreset = PresetFileReader::DecodedPreset;

    static_assert(std::is_nothrow_move_constructible_v<DecodedPreset>);
    static_assert(std::is_nothrow_move_assignable_v<DecodedPreset>);
    static_assert(!std::is_copy_constructible_v<DecodedPreset>);
    static_assert(!std::is_copy_assignable_v<DecodedPreset>);
    static_assert(!std::is_default_constructible_v<DecodedPreset>);
    static_assert(!std::is_constructible_v<DecodedPreset, const juce::var&, const DocumentDetails&>);
    static_assert(!std::is_constructible_v<DecodedPreset, juce::var&&, std::unique_ptr<DocumentDetails>>);
    static_assert(std::is_same_v<decltype(std::declval<const DecodedPreset&>().root()), const juce::var&>);

    constexpr int presetMagic = static_cast<int>(0xc0dedbad);
    const juce::String emptyPreset = R"({"format":"amaranth-preset","schemaVersion":2,"preset":{}})";
    const juce::String headerXml =
            "<PresetDetails name=\"Header\" author=\"Header author\" pack=\"Header pack\" "
            "productVersion=\"1.8\" revision=\"7\" rating=\"2.5\" date=\"1000\" modified=\"2000\">"
            "<Tag value=\"header tag\"/></PresetDetails>";

    DocumentDetails fallbackDetails() {
        DocumentDetails details;
        details.setName("Fallback name longer than the legacy header's forty-character limit");
        details.setAuthor("Fallback author longer than the legacy header's fifty-character limit");
        details.setPack("Fallback pack longer than the legacy header's forty-character limit");
        details.setFilename("persisted-original.cyc");
        details.setRating(4.125);
        details.setRevision(19);
        details.setSizeBytes(123456);
        details.setDateMillis(9007199254740993LL);
        details.setModifiedMillis(9007199254740995LL);
        details.setProductVersion(1.75);
        details.setIsRemote(true);
        details.setIsWave(true);
        details.setNewlyDownloaded(true);
        details.setTags({ "one", "two", "three", "four", "five", "six", "seven", "eight",
                          "ninth tag longer than twenty characters" });
        details.getSuppressDateFlag() = true;
        details.getSuppressRevFlag() = true;
        return details;
    }

    void requireDetails(DocumentDetails& actual, DocumentDetails& expected) {
        REQUIRE(actual.getName() == expected.getName());
        REQUIRE(actual.getAuthor() == expected.getAuthor());
        REQUIRE(actual.getPack() == expected.getPack());
        REQUIRE(actual.getFilename() == expected.getFilename());
        REQUIRE(actual.getRating() == expected.getRating());
        REQUIRE(actual.getRevision() == expected.getRevision());
        REQUIRE(actual.getSizeBytes() == expected.getSizeBytes());
        REQUIRE(actual.getDateMillis() == expected.getDateMillis());
        REQUIRE(actual.getModifMillis() == expected.getModifMillis());
        REQUIRE(actual.getProductVersion() == expected.getProductVersion());
        REQUIRE(actual.isRemote() == expected.isRemote());
        REQUIRE(actual.isWave() == expected.isWave());
        REQUIRE(actual.isNew() == expected.isNew());
        REQUIRE(actual.getTags() == expected.getTags());
        REQUIRE(actual.getSuppressDateFlag() == expected.getSuppressDateFlag());
        REQUIRE(actual.getSuppressRevFlag() == expected.getSuppressRevFlag());
    }

    juce::MemoryBlock presetBytes(const juce::String& text, const juce::String& header = {}) {
        juce::MemoryOutputStream output;
        if (header.isNotEmpty()) {
            const int detailsSize = header.getNumBytesAsUTF8() + 1;
            REQUIRE(detailsSize <= PresetFileReader::headerSizeBytes - 8);
            output.writeInt(presetMagic);
            output.writeInt(detailsSize);
            output.writeString(header);
            output.writeRepeatedByte(0, PresetFileReader::headerSizeBytes - 8 - detailsSize);
        }
        {
            juce::GZIPCompressorOutputStream compressor(&output, 5);
            REQUIRE(compressor.write(text.toRawUTF8(), text.getNumBytesAsUTF8()));
            compressor.flush();
        }
        return output.getMemoryBlock();
    }

    std::optional<DecodedPreset> decode(const juce::String& text, const DocumentDetails& fallback,
                                       const juce::String& header = {}) {
        const auto bytes = presetBytes(text, header);
        juce::MemoryInputStream input(bytes, false);
        return PresetFileReader::readDetached(&input, fallback, presetMagic);
    }

    juce::File fixtureFile(const char* filename) {
        return juce::File(LIB_ROOT).getParentDirectory()
                .getChildFile("cycle/content/presets").getChildFile(filename);
    }

    void addArchiveText(juce::ZipFile::Builder& builder, const juce::String& filename,
                        const juce::String& text) {
        builder.addEntry(new juce::MemoryInputStream(text.toRawUTF8(), text.getNumBytesAsUTF8(), true),
                         5, filename, juce::Time());
    }

    void writeArchive(juce::ZipFile::Builder& builder, const juce::File& file) {
        std::unique_ptr<juce::FileOutputStream> output(file.createOutputStream());
        REQUIRE(output != nullptr);
        REQUIRE(output->openedOk());
        REQUIRE(builder.writeToStream(*output, nullptr));
    }

    struct LoadListener final : Document::Listener {
        LoadListener(Document& document, std::vector<juce::String>& events, const juce::String& name) :
                document (document)
            ,   events   (events)
            ,   name     (name) {
            document.addListener(this);
        }

        ~LoadListener() override {
            document.removeListener(this);
        }

        void documentAboutToLoad() override {
            events.push_back(name + ":about:" + document.getDetails().getName());
        }

        void documentHasLoaded() override {
            events.push_back(name + ":loaded:" + document.getDetails().getName());
        }

        Document& document;
        std::vector<juce::String>& events;
        juce::String name;
    };

    struct RecordingSection final : Savable, SingletonAccessor {
        RecordingSection(Document& document, std::vector<juce::String>& events, const juce::String& name) :
                SingletonAccessor (nullptr, name)
            ,   document          (document)
            ,   events            (events) {
        }

        void writeXML(juce::XmlElement*) const override {}
        bool readXML(const juce::XmlElement*) override { return false; }

        bool readJSON(const juce::var& json) override {
            events.push_back(name + ":read:" + document.getDetails().getName());
            value = PresetJson::intProperty(json, "value", -2);
            version = document.getVersionValue();
            return accepted;
        }

        void readMissingJSON() override {
            events.push_back(name + ":missing:" + document.getDetails().getName());
            value = -1;
            version = document.getVersionValue();
        }

        bool accepted = true;
        int value = 73;
        double version = 0.0;
        Document& document;
        std::vector<juce::String>& events;
    };
}

TEST_CASE("Decoded presets own detached details across moves and are consumed once",
          "[preset][decoded-preset][ownership]") {
    auto fallback = fallbackDetails();
    auto expected = fallbackDetails();
    fallback.getSuppressDateFlag() = false;
    expected.getSuppressDateFlag() = false;
    auto decoded = decode(emptyPreset, fallback);
    REQUIRE(decoded.has_value());
    requireDetails(fallback, expected);

    DecodedPreset moved(std::move(*decoded));
    REQUIRE(decoded->root().isVoid());
    auto replacement = decode(emptyPreset, fallback, headerXml);
    REQUIRE(replacement.has_value());
    *replacement = std::move(moved);
    // JUCE var move-assignment may swap payloads; the detached details token controls consumption.

    fallback.setName("Changed after decoding");
    fallback.setTags({ "Changed after decoding" });
    fallback.getSuppressDateFlag() = true;
    fallback.getSuppressRevFlag() = false;
    Document document(nullptr);
    document.getDetails().getSuppressDateFlag() = true;
    document.getDetails().getSuppressRevFlag() = false;
    std::vector<juce::String> events;
    LoadListener listener(document, events, "listener");

    REQUIRE_FALSE(document.applyDecoded(std::move(moved)));
    REQUIRE(events.empty());
    REQUIRE(document.applyDecoded(std::move(*replacement)));
    requireDetails(document.getDetails(), expected);
    REQUIRE(replacement->root().isVoid());
    REQUIRE(events == std::vector<juce::String> {
            "listener:about:" + expected.getName(), "listener:loaded:" + expected.getName() });
    REQUIRE_FALSE(document.applyDecoded(std::move(*replacement)));
    REQUIRE(events.size() == 2);
}

TEST_CASE("Fresh default details are safe detached fallback without caller flag initialization",
          "[preset][decoded-preset][details][defaults]") {
    DocumentDetails fallback;
    DocumentDetails expected;
    REQUIRE_FALSE(fallback.getSuppressDateFlag());
    REQUIRE_FALSE(fallback.getSuppressRevFlag());
    auto decoded = decode(emptyPreset, fallback);
    REQUIRE(decoded.has_value());
    requireDetails(fallback, expected);

    Document document(nullptr);
    document.getDetails().getSuppressDateFlag() = true;
    document.getDetails().getSuppressRevFlag() = true;
    REQUIRE(document.applyDecoded(std::move(*decoded)));
    requireDetails(document.getDetails(), expected);
}

TEST_CASE("Detached filename decoding matches the existing real preset reader",
          "[preset][decoded-preset][file]") {
    DocumentDetails fallback;
    for (const char* filename : { "SimpleBass.cyc", "Epiano2.cyc", "Cello.cyc" }) {
        INFO(filename);
        const auto file = fixtureFile(filename);
        REQUIRE(file.existsAsFile());
        auto decoded = PresetFileReader::readDetached(file.getFullPathName(), fallback, presetMagic);
        REQUIRE(decoded.has_value());
        const auto expected = PresetFileReader::read(file.getFullPathName(), presetMagic);
        REQUIRE(juce::JSON::toString(decoded->root(), true) == juce::JSON::toString(expected, true));
    }
}

TEST_CASE("Detached filename decoding retains archived XML and archive details precedence",
          "[preset][decoded-preset][archive]") {
    std::unique_ptr<juce::InputStream> input(fixtureFile("Epiano2.cyc").createInputStream());
    REQUIRE(input != nullptr);
    auto fallback = fallbackDetails();
    REQUIRE(PresetFileReader::readHeader(input.get(), fallback, presetMagic));
    juce::GZIPDecompressorInputStream decompressor(input.get(), false);
    const auto xml = decompressor.readEntireStreamAsString();
    REQUIRE(xml.trimStart().startsWithChar('<'));

    juce::ZipFile::Builder builder;
    addArchiveText(builder, "Epiano.cyc.PRESET", xml);
    addArchiveText(builder, "ignored.txt", "not XML");
    addArchiveText(builder, "Epiano.cyc.DETAILS", headerXml);
    juce::TemporaryFile archive(".cyc");
    writeArchive(builder, archive.getFile());

    DocumentDetails defaults;
    auto decoded = PresetFileReader::readDetached(archive.getFile().getFullPathName(), defaults, presetMagic);
    REQUIRE(decoded.has_value());
    const auto expected = PresetFileReader::read(archive.getFile().getFullPathName(), presetMagic);
    REQUIRE(juce::JSON::toString(decoded->root(), true) == juce::JSON::toString(expected, true));
    REQUIRE(defaults.getName() == "Untitled");

    Document document(nullptr);
    REQUIRE(document.applyDecoded(std::move(*decoded)));
    REQUIRE(document.getDetails().getName() == "Header");
    REQUIRE(document.getDetails().getAuthor() == "Header author");
    REQUIRE(document.getDetails().getRevision() == 7);
    REQUIRE(document.getDetails().getFilename().isEmpty());
}

TEST_CASE("Detached streams retain legacy decoding for headerless and prefixed real presets",
          "[preset][decoded-preset][stream]") {
    constexpr int prefixSize = 37;
    for (const char* filename : { "SimpleBass.cyc", "Epiano2.cyc", "Cello.cyc" }) {
        INFO(filename);
        juce::MemoryBlock bytes;
        REQUIRE(fixtureFile(filename).loadFileAsData(bytes));
        REQUIRE(bytes.getSize() > PresetFileReader::headerSizeBytes);
        for (const bool withHeader : { true, false }) {
            INFO("withHeader=" << withHeader);
            const int offset = withHeader ? 0 : PresetFileReader::headerSizeBytes;
            juce::MemoryOutputStream embedded;
            embedded.writeRepeatedByte(0x5a, prefixSize);
            embedded.write(static_cast<const char*>(bytes.getData()) + offset, bytes.getSize() - offset);
            juce::MemoryInputStream legacyInput(embedded.getData(), embedded.getDataSize(), false);
            juce::MemoryInputStream detachedInput(embedded.getData(), embedded.getDataSize(), false);
            REQUIRE(legacyInput.setPosition(prefixSize));
            REQUIRE(detachedInput.setPosition(prefixSize));
            auto fallback = fallbackDetails();
            auto expectedDetails = fallbackDetails();
            auto decoded = PresetFileReader::readDetached(&detachedInput, fallback, presetMagic);
            REQUIRE(decoded.has_value());
            const auto expected = PresetFileReader::read(&legacyInput, expectedDetails, presetMagic);
            REQUIRE(juce::JSON::toString(decoded->root(), true) == juce::JSON::toString(expected, true));
            auto unchanged = fallbackDetails();
            requireDetails(fallback, unchanged);
            const auto detailsJson = PresetJson::property(PresetJson::property(expected, "preset"), "details");
            if (!detailsJson.isVoid()) {
                REQUIRE(expectedDetails.readJSON(detailsJson));
            }
            Document document(nullptr);
            REQUIRE(document.applyDecoded(std::move(*decoded)));
            requireDetails(document.getDetails(), expectedDetails);
        }
    }
}

TEST_CASE("Detached rejection never changes live details or sends load notifications",
          "[preset][decoded-preset][invalid]") {
    Document document(nullptr);
    document.getDetails() = fallbackDetails();
    document.getDetails().getSuppressDateFlag() = true;
    document.getDetails().getSuppressRevFlag() = true;
    auto expected = fallbackDetails();
    std::vector<juce::String> events;
    LoadListener listener(document, events, "listener");

    for (const char* text : {
            "not XML", "{invalid JSON", "[]",
            R"({"preset":{}})",
            R"({"format":"other","schemaVersion":2,"preset":{}})",
            R"({"format":"amaranth-preset","preset":{}})",
            R"({"format":"amaranth-preset","schemaVersion":1,"preset":{}})",
            R"({"format":"amaranth-preset","schemaVersion":2.5,"preset":{}})",
            R"({"format":"amaranth-preset","schemaVersion":"2","preset":{}})",
            R"({"format":"amaranth-preset","schemaVersion":true,"preset":{}})",
            R"({"format":"amaranth-preset","schemaVersion":2})",
            R"({"format":"amaranth-preset","schemaVersion":2,"preset":null})",
            R"({"format":"amaranth-preset","schemaVersion":2,"preset":[]})" }) {
        INFO(text);
        REQUIRE_FALSE(decode(text, document.getDetails(), headerXml).has_value());
        requireDetails(document.getDetails(), expected);
        REQUIRE(events.empty());
    }
    REQUIRE_FALSE(PresetFileReader::readDetached(nullptr, document.getDetails(), presetMagic).has_value());
    juce::TemporaryFile missing(".cyc");
    REQUIRE_FALSE(missing.getFile().exists());
    REQUIRE_FALSE(PresetFileReader::readDetached(
            missing.getFile().getFullPathName(), document.getDetails(), presetMagic).has_value());
    juce::ZipFile::Builder builder;
    addArchiveText(builder, "Only.details", headerXml);
    juce::TemporaryFile archive(".cyc");
    writeArchive(builder, archive.getFile());
    REQUIRE_FALSE(PresetFileReader::readDetached(
            archive.getFile().getFullPathName(), document.getDetails(), presetMagic).has_value());
    requireDetails(document.getDetails(), expected);
    REQUIRE(events.empty());
}

TEST_CASE("Detached application preserves body header and fallback details precedence",
          "[preset][decoded-preset][details]") {
    auto fallback = fallbackDetails();
    auto expected = fallbackDetails();
    juce::String text = emptyPreset;
    juce::String header;

    SECTION("Missing body and header details preserve every fallback field") {
    }
    SECTION("Header details replace only the fields read by the existing XML reader") {
        header = headerXml;
        const auto element = juce::parseXML(header);
        REQUIRE(expected.readXML(element.get()));
    }
    SECTION("Body details replace header values and retain existing missing-field defaults") {
        header = headerXml;
        text = R"({"format":"amaranth-preset","schemaVersion":2,"preset":{
                    "details":{"name":"Body","productVersion":3.25,"revision":11}}})";
        const auto body = PresetJson::property(PresetJson::property(juce::JSON::parse(text), "preset"), "details");
        REQUIRE(expected.readJSON(body));
        REQUIRE(expected.getAuthor() == "Anonymous");
        REQUIRE(expected.getFilename().isEmpty());
    }
    SECTION("Unreadable body details retain header values without rejecting sparse sections") {
        header = headerXml;
        text = R"({"format":"amaranth-preset","schemaVersion":2,"preset":{"details":false}})";
        const auto element = juce::parseXML(header);
        REQUIRE(expected.readXML(element.get()));
    }

    auto decoded = decode(text, fallback, header);
    REQUIRE(decoded.has_value());
    auto unchanged = fallbackDetails();
    requireDetails(fallback, unchanged);
    Document document(nullptr);
    REQUIRE(document.applyDecoded(std::move(*decoded)));
    requireDetails(document.getDetails(), expected);
}

TEST_CASE("Detached filename reads never substitute the input path for persisted details",
          "[preset][decoded-preset][filename][details]") {
    auto fallback = fallbackDetails();
    for (const auto& text : { emptyPreset,
            juce::String(R"({"format":"amaranth-preset","schemaVersion":2,"preset":{
                              "details":{"filename":"body-stored.cyc"}}})") }) {
        const auto bytes = presetBytes(text);
        juce::TemporaryFile file(".cyc");
        REQUIRE(file.getFile().replaceWithData(bytes.getData(), bytes.getSize()));
        auto decoded = PresetFileReader::readDetached(file.getFile().getFullPathName(), fallback, presetMagic);
        REQUIRE(decoded.has_value());
        Document document(nullptr);
        REQUIRE(document.applyDecoded(std::move(*decoded)));
        const auto bodyDetails = PresetJson::property(PresetJson::property(juce::JSON::parse(text), "preset"), "details");
        const auto expectedFilename = bodyDetails.isVoid() ? fallback.getFilename() : juce::String("body-stored.cyc");
        REQUIRE(document.getDetails().getFilename() == expectedFilename);
        const auto savedDetails = PresetJson::property(PresetJson::property(document.exportPresetJSON(), "preset"), "details");
        REQUIRE(PresetJson::stringProperty(savedDetails, "filename") == expectedFilename);
    }
}

TEST_CASE("Legacy open rejects malformed outer objects before changing details or notifying sections",
          "[preset][decoded-preset][legacy-rejection]") {
    SingletonRepo repo;
    AppConstants constants(&repo);
    constants.setConstant(Constants::DocMagicCode, presetMagic);
    repo.addExternal(&constants);
    Document document(&repo);
    std::vector<juce::String> events;
    LoadListener listener(document, events, "listener");
    RecordingSection oscillator(document, events, "OscControlPanel");
    document.registerSavable(&oscillator);
    const auto accepted = presetBytes(R"({"preset":{
            "details":{"name":"Accepted"},"oscControls":{"value":17}}})");
    juce::MemoryInputStream initialInput(accepted, false);
    REQUIRE(document.open(&initialInput));
    REQUIRE(oscillator.value == 17);
    DocumentDetails expected(document.getDetails());
    events.clear();

    for (const char* text : {
            R"({"format":"amaranth-preset","schemaVersion":2,"preset":42})",
            R"({"preset":[]})", R"({"preset":null})", R"({"format":"amaranth-preset"})",
            "{invalid JSON", "not XML" }) {
        INFO(text);
        for (const bool withHeader : { true, false }) {
            INFO("withHeader=" << withHeader);
            const auto bytes = presetBytes(text, withHeader ? headerXml : juce::String());
            juce::MemoryInputStream input(bytes, false);
            REQUIRE_FALSE(document.open(&input));
            requireDetails(document.getDetails(), expected);
            REQUIRE(events.empty());
            REQUIRE(oscillator.value == 17);
        }
    }
}

TEST_CASE("Legacy open retains tolerant schema and sparse-section acceptance after outer admission",
          "[preset][decoded-preset][legacy-compatibility]") {
    SingletonRepo repo;
    AppConstants constants(&repo);
    constants.setConstant(Constants::DocMagicCode, presetMagic);
    repo.addExternal(&constants);
    Document document(&repo);
    std::vector<juce::String> events;
    LoadListener listener(document, events, "listener");
    RecordingSection oscillator(document, events, "OscControlPanel");
    document.registerSavable(&oscillator);

    for (const char* text : {
            R"({"preset":{}})",
            R"({"format":"legacy-unchecked","schemaVersion":-4,"preset":{}})",
            R"({"preset":{"details":false,"unknown":{"value":99}}})" }) {
        INFO(text);
        events.clear();
        const auto bytes = presetBytes(text, headerXml);
        juce::MemoryInputStream input(bytes, false);
        REQUIRE(document.open(&input));
        REQUIRE(events == std::vector<juce::String> {
                "listener:about:Header", "OscControlPanel:missing:Header", "listener:loaded:Header" });
        REQUIRE(oscillator.value == -1);
        REQUIRE(document.getDetails().getName() == "Header");
    }
}

TEST_CASE("Detached and legacy application retain exact listener binding and missing-section order",
          "[preset][decoded-preset][ordering][compatibility]") {
    const juce::String text = R"({"format":"amaranth-preset","schemaVersion":2,"preset":{
            "effects":{"value":30},"oscControls":{"value":20},"meshLibrary":{"value":10},
            "details":{"name":"Body","productVersion":3.25},"unknown":{"value":99}}})";
    for (const bool detached : { true, false }) {
        INFO("detached=" << detached);
        SingletonRepo repo;
        AppConstants constants(&repo);
        constants.setConstant(Constants::DocMagicCode, presetMagic);
        repo.addExternal(&constants);
        Document document(&repo);
        std::vector<juce::String> events;
        LoadListener first(document, events, "first");
        LoadListener second(document, events, "second");
        RecordingSection meshSlot(document, events, "MeshLibrary");
        RecordingSection meshOwner(document, events, "MeshOwner");
        RecordingSection ignored(document, events, "UnknownSource");
        RecordingSection oscillator(document, events, "OscControlPanel");
        RecordingSection settings(document, events, "Settings");
        RecordingSection effects(document, events, "EffectGuiRegistry");
        document.registerSavable(&meshSlot);
        document.registerSavable(&ignored);
        document.registerSavable(&oscillator);
        document.registerSavable(&settings);
        document.registerSavable(&effects);
        document.bindSection(meshSlot, meshOwner, "meshLibrary", "MeshLibrary");
        meshOwner.accepted = false;
        auto fallback = fallbackDetails();
        document.getDetails() = fallback;
        document.getDetails().getSuppressDateFlag() = true;
        document.getDetails().getSuppressRevFlag() = true;

        if (detached) {
            auto decoded = decode(text, document.getDetails(), headerXml);
            REQUIRE(decoded.has_value());
            REQUIRE(events.empty());
            REQUIRE(document.getDetails().getName() == fallback.getName());
            REQUIRE(document.applyDecoded(std::move(*decoded)));
        } else {
            const auto bytes = presetBytes(text, headerXml);
            juce::MemoryInputStream input(bytes, false);
            REQUIRE(document.open(&input));
        }
        REQUIRE(events == std::vector<juce::String> {
                "first:about:Header", "second:about:Header", "MeshOwner:read:Body",
                "OscControlPanel:read:Body", "Settings:missing:Body", "EffectGuiRegistry:read:Body",
                "first:loaded:Body", "second:loaded:Body" });
        REQUIRE(meshSlot.value == 73);
        REQUIRE(ignored.value == 73);
        REQUIRE(meshOwner.value == 10);
        REQUIRE(oscillator.value == 20);
        REQUIRE(settings.value == -1);
        REQUIRE(effects.value == 30);
        REQUIRE(meshOwner.version == 3.25);
        REQUIRE(settings.version == 3.25);

        events.clear();
        const juce::String sparse = detached ? emptyPreset : juce::String(R"({"preset":{}})");
        if (detached) {
            auto decoded = decode(sparse, document.getDetails());
            REQUIRE(decoded.has_value());
            REQUIRE(document.applyDecoded(std::move(*decoded)));
        } else {
            const auto bytes = presetBytes(sparse);
            juce::MemoryInputStream input(bytes, false);
            REQUIRE(document.open(&input));
        }
        REQUIRE(events == std::vector<juce::String> {
                "first:about:Body", "second:about:Body", "MeshOwner:missing:Body",
                "OscControlPanel:missing:Body", "Settings:missing:Body", "EffectGuiRegistry:missing:Body",
                "first:loaded:Body", "second:loaded:Body" });
        REQUIRE(meshOwner.value == -1);
        REQUIRE(oscillator.value == -1);
        REQUIRE(effects.value == -1);
    }
}
