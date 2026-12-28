#include <catch2/catch_test_macros.hpp>

#include "../src/App/Doc/DocumentDetails.h"
#include "../src/App/Doc/PresetFileReader.h"
#include "../src/App/Doc/PresetJson.h"

namespace {
    constexpr int presetMagic = static_cast<int>(0xc0dedbad);

    struct PresetFixture {
        const char* filename;
        int vertices;
        int cubes;
    };

    const PresetFixture fixtures[] = {
        { "SimpleBass.cyc", 224, 28 },
        { "Epiano2.cyc", 32, 4 },
        { "Cello.cyc", 40, 5 }
    };

    juce::File fixtureFile(const char* filename) {
        return juce::File(LIB_ROOT).getParentDirectory()
                .getChildFile("cycle/content/presets").getChildFile(filename);
    }

    void requireTimeMesh(const juce::var& root, int vertices, int cubes) {
        REQUIRE(PresetJson::stringProperty(root, "format") == "amaranth-preset");
        REQUIRE(PresetJson::intProperty(root, "schemaVersion") == 2);

        const auto preset = PresetJson::property(root, "preset");
        const auto library = PresetJson::property(preset, "meshLibrary");
        const auto groupsValue = PresetJson::property(library, "groups");
        const auto* groups = groupsValue.getArray();
        REQUIRE(groups != nullptr);
        REQUIRE(groups->size() > 4);

        const auto layersValue = PresetJson::property(groups->getReference(4), "layers");
        const auto* layers = layersValue.getArray();
        REQUIRE(layers != nullptr);
        REQUIRE_FALSE(layers->isEmpty());

        const auto mesh = PresetJson::property(layers->getReference(0), "mesh");
        const auto vertexValue = PresetJson::property(mesh, "vertices");
        const auto cubeValue = PresetJson::property(mesh, "cubes");
        REQUIRE(vertexValue.getArray() != nullptr);
        REQUIRE(cubeValue.getArray() != nullptr);
        REQUIRE(vertexValue.getArray()->size() == vertices);
        REQUIRE(cubeValue.getArray()->size() == cubes);
    }

    juce::MemoryBlock compressedPayload(const juce::String& text) {
        juce::MemoryOutputStream output;
        {
            juce::GZIPCompressorOutputStream compressor(&output, 5);
            REQUIRE(compressor.write(text.toRawUTF8(), text.getNumBytesAsUTF8()));
            compressor.flush();
        }
        return output.getMemoryBlock();
    }

    void addArchiveText(juce::ZipFile::Builder& builder,
                        const juce::String& filename, const juce::String& text) {
        builder.addEntry(
                new juce::MemoryInputStream(text.toRawUTF8(), text.getNumBytesAsUTF8(), true),
                5,
                filename,
                juce::Time());
    }

    void writeArchive(juce::ZipFile::Builder& builder, const juce::File& file) {
        std::unique_ptr<juce::FileOutputStream> output(file.createOutputStream());
        REQUIRE(output != nullptr);
        REQUIRE(output->openedOk());
        REQUIRE(builder.writeToStream(*output, nullptr));
    }
}

TEST_CASE("PresetFileReader reads real legacy XML and current JSON presets without GUI initialization",
          "[preset][file-reader]") {
    for (const auto& fixture : fixtures) {
        INFO(fixture.filename);
        const auto file = fixtureFile(fixture.filename);
        REQUIRE(file.existsAsFile());

        const auto root = PresetFileReader::read(file.getFullPathName(), presetMagic);
        requireTimeMesh(root, fixture.vertices, fixture.cubes);
    }
}

TEST_CASE("PresetFileReader preserves embedded stream offsets with and without a header",
          "[preset][file-reader][stream]") {
    constexpr int prefixSize = 37;

    for (const auto& fixture : fixtures) {
        INFO(fixture.filename);
        const auto file = fixtureFile(fixture.filename);
        juce::MemoryBlock bytes;
        REQUIRE(file.loadFileAsData(bytes));
        REQUIRE(bytes.getSize() > PresetFileReader::headerSizeBytes);
        const auto expected = PresetFileReader::read(file.getFullPathName(), presetMagic);

        for (const bool withHeader : { true, false }) {
            INFO("withHeader=" << withHeader);
            juce::MemoryInputStream original(bytes, false);
            DocumentDetails details;
            REQUIRE(PresetFileReader::readHeader(&original, details, presetMagic));
            REQUIRE(original.getPosition() == PresetFileReader::headerSizeBytes);
            const auto expectedName = details.getName();

            const int payloadOffset = withHeader ? 0 : PresetFileReader::headerSizeBytes;
            juce::MemoryOutputStream embedded;
            embedded.writeRepeatedByte(0x5a, prefixSize);
            embedded.write(
                    static_cast<const char*>(bytes.getData()) + payloadOffset,
                    bytes.getSize() - payloadOffset);

            if (withHeader) {
                details.setName("Header must replace this name");
            }

            juce::MemoryInputStream input(embedded.getData(), embedded.getDataSize(), false);
            REQUIRE(input.setPosition(prefixSize));
            const auto root = PresetFileReader::read(&input, details, presetMagic);

            requireTimeMesh(root, fixture.vertices, fixture.cubes);
            REQUIRE(details.getName() == expectedName);
            REQUIRE(juce::JSON::toString(root, true) == juce::JSON::toString(expected, true));
        }
    }
}

TEST_CASE("PresetFileReader migrates archived real XML with archive details",
          "[preset][file-reader][archive]") {
    const auto file = fixtureFile("Epiano2.cyc");
    std::unique_ptr<juce::InputStream> input(file.createInputStream());
    REQUIRE(input != nullptr);
    DocumentDetails details;
    REQUIRE(PresetFileReader::readHeader(input.get(), details, presetMagic));
    juce::GZIPDecompressorInputStream decompressor(input.get(), false);
    const auto xml = decompressor.readEntireStreamAsString();
    REQUIRE(xml.trimStart().startsWithChar('<'));

    juce::ZipFile::Builder builder;
    addArchiveText(builder, "Epiano.cyc.PRESET", xml);
    addArchiveText(builder, "ignored.txt", "not XML");
    addArchiveText(builder, "Epiano.cyc.DETAILS",
                   "<PresetDetails name=\"Archived Epiano\" author=\"Archive author\" "
                   "productVersion=\"1.8\" revision=\"7\" date=\"1000\" modified=\"2000\"/>");
    juce::TemporaryFile archive(".cyc");
    writeArchive(builder, archive.getFile());

    const auto root = PresetFileReader::read(archive.getFile().getFullPathName(), presetMagic);
    requireTimeMesh(root, 32, 4);
    const auto preset = PresetJson::property(root, "preset");
    const auto archivedDetails = PresetJson::property(preset, "details");
    REQUIRE(PresetJson::stringProperty(archivedDetails, "name") == "Archived Epiano");
    REQUIRE(PresetJson::stringProperty(archivedDetails, "author") == "Archive author");
    REQUIRE(PresetJson::intProperty(archivedDetails, "revision") == 7);

    const auto original = PresetFileReader::read(file.getFullPathName(), presetMagic);
    const auto originalPreset = PresetJson::property(original, "preset");
    REQUIRE(juce::JSON::toString(PresetJson::property(preset, "meshLibrary"), true)
            == juce::JSON::toString(PresetJson::property(originalPreset, "meshLibrary"), true));
}

TEST_CASE("PresetFileReader rejects missing files null streams and malformed payloads",
          "[preset][file-reader][invalid]") {
    juce::TemporaryFile missing(".cyc");
    REQUIRE_FALSE(missing.getFile().exists());
    REQUIRE(PresetFileReader::read(missing.getFile().getFullPathName(), presetMagic).isVoid());

    DocumentDetails details;
    REQUIRE(PresetFileReader::read(nullptr, details, presetMagic).isVoid());
    REQUIRE_FALSE(PresetFileReader::readHeader(nullptr, details, presetMagic));

    SECTION("Malformed compressed XML preserves the legacy false result") {
        const auto bytes = compressedPayload("not XML");
        juce::TemporaryFile malformed(".cyc");
        REQUIRE(malformed.getFile().replaceWithData(bytes.getData(), bytes.getSize()));
        const auto root = PresetFileReader::read(malformed.getFile().getFullPathName(), presetMagic);
        REQUIRE(root.isBool());
        REQUIRE_FALSE(static_cast<bool>(root));
    }

    SECTION("Malformed compressed JSON has no decoded root") {
        const auto bytes = compressedPayload("{invalid JSON");
        juce::MemoryInputStream input(bytes, false);
        REQUIRE(PresetFileReader::read(&input, details, presetMagic).isVoid());
    }

    SECTION("An archive without a preset has no decoded root") {
        juce::ZipFile::Builder builder;
        addArchiveText(builder, "Only.details", "<PresetDetails name=\"No preset\"/>");
        juce::TemporaryFile archive(".cyc");
        writeArchive(builder, archive.getFile());
        REQUIRE(PresetFileReader::read(archive.getFile().getFullPathName(), presetMagic).isVoid());
    }
}

TEST_CASE("PresetFileReader header probing retains the existing seek contract",
          "[preset][file-reader][header]") {
    const auto file = fixtureFile("Cello.cyc");
    std::unique_ptr<juce::InputStream> input(file.createInputStream());
    REQUIRE(input != nullptr);
    DocumentDetails details;
    details.setName("Unchanged on wrong magic");

    REQUIRE_FALSE(PresetFileReader::readHeader(input.get(), details, 0x12345678));
    REQUIRE(input->getPosition() == 4);
    REQUIRE(details.getName() == "Unchanged on wrong magic");
    REQUIRE(input->setPosition(0));
    REQUIRE(PresetFileReader::readHeader(input.get(), details, presetMagic));
    REQUIRE(input->getPosition() == PresetFileReader::headerSizeBytes);
    REQUIRE(details.getName() != "Unchanged on wrong magic");
}
