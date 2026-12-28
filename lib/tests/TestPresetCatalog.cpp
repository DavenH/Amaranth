#include <atomic>
#include <future>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "../src/App/Doc/PresetCatalog.h"
#include "../src/App/Doc/PresetFileReader.h"
#include "../src/App/Doc/PresetJson.h"
#include "../src/Util/FilterableList.h"

namespace {
    constexpr int presetMagic = static_cast<int>(0xc0dedbad);
    const juce::String headerXml =
            "<PresetDetails name=\"Header\" author=\"Header author\" pack=\"Header pack\" "
            "revision=\"7\" rating=\"2.5\" date=\"1000\" modified=\"2000\" productVersion=\"1.8\">"
            "<Tag value=\"header tag\"/></PresetDetails>";

    static_assert(!std::is_base_of_v<juce::Component, PresetCatalog>);
    static_assert(!std::is_base_of_v<juce::Component, FilteredCollection<DocumentDetails>>);
    static_assert(std::is_base_of_v<FilteredCollection<DocumentDetails>, FilterableList<DocumentDetails>>);

    struct CatalogFiles {
        CatalogFiles() {
            REQUIRE(root.createDirectory().wasOk());
        }

        ~CatalogFiles() {
            (void) root.deleteRecursively();
        }

        juce::File write(const juce::String& name, const juce::MemoryBlock& body,
                         const juce::String& header = {}) {
            juce::MemoryOutputStream output;

            if (header.isNotEmpty()) {
                const int size = header.getNumBytesAsUTF8() + 1;
                REQUIRE(size <= PresetFileReader::headerSizeBytes - 8);
                output.writeInt(presetMagic);
                output.writeInt(size);
                output.writeString(header);
                output.writeRepeatedByte(0, PresetFileReader::headerSizeBytes - 8 - size);
            }

            {
                juce::GZIPCompressorOutputStream compressor(&output, 5);
                REQUIRE(compressor.write(body.getData(), body.getSize()));
                compressor.flush();
            }

            const auto file = root.getChildFile(name);
            REQUIRE(file.getParentDirectory().createDirectory().wasOk());
            REQUIRE(file.replaceWithData(output.getData(), output.getDataSize()));
            return file;
        }

        juce::File write(const juce::String& name, const juce::String& body,
                         const juce::String& header = {}) {
            return write(name, juce::MemoryBlock(body.toRawUTF8(), body.getNumBytesAsUTF8()), header);
        }

        juce::StringArray roots() const { return { root.getFullPathName() }; }

        juce::TemporaryFile temporary;
        juce::File root = temporary.getFile();
    };

    DocumentDetails details(const juce::String& name, const juce::String& author = "Mira",
                            const juce::String& pack = "Night", const juce::StringArray& tags = {}) {
        DocumentDetails result;
        result.setName(name);
        result.setAuthor(author);
        result.setPack(pack);
        result.setTags(tags);
        return result;
    }

    juce::String jsonFor(const DocumentDetails& details) {
        auto preset = PresetJson::object();
        preset->setProperty("details", details.writeJSON());
        preset->setProperty("meshLibrary", "Not an admissible mesh or synth document");
        auto root = PresetJson::object();
        root->setProperty("preset", PresetJson::toVar(preset));
        return juce::JSON::toString(PresetJson::toVar(root));
    }

    void writeArchive(const juce::File& file) {
        juce::ZipFile::Builder builder;
        const juce::String xml = "<Preset><PresetDetails name=\"Archived\"/></Preset>";
        builder.addEntry(new juce::MemoryInputStream(xml.toRawUTF8(), xml.getNumBytesAsUTF8(), true),
                         5, "Archived.preset", juce::Time());
        std::unique_ptr<juce::FileOutputStream> output(file.createOutputStream());
        REQUIRE(output != nullptr);
        REQUIRE(output->openedOk());
        REQUIRE(builder.writeToStream(*output, nullptr));
    }

    struct DataCollection : FilteredCollection<DocumentDetails> {
        explicit DataCollection(const PresetCatalogScan& scan) {
            allItems.addArray(scan.rows);
        }
    };
}

TEST_CASE("Preset catalog preserves the browser's metadata-only format and directory boundary",
          "[preset][catalog][files]") {
    CatalogFiles files;
    const auto headered = files.write("Header.cyc", jsonFor(details("Ignored body metadata")), headerXml);
    auto metadata = details(juce::String::fromUTF8(u8"Écho"), juce::String::fromUTF8(u8"Zoë"),
                            "Glass", { "Air", "Soft" });
    metadata.setFilename("forged-metadata-path.cyc");
    metadata.setSizeBytes(1);
    metadata.setRevision(12);
    const auto json = files.write("Json.cyc", " \n" + jsonFor(metadata));
    const auto defaults = files.write("Filename must not replace JSON defaults.cyc",
                                      "{\"preset\":{\"details\":{}}}");
    juce::MemoryOutputStream utf16;
    for (const char16_t unit : std::u16string(u"\ufeff \n{\"preset\":{\"details\":{\"name\":\"Écho16\"}}}")) {
        utf16.writeShort(static_cast<short>(unit));
    }
    const auto encoded = files.write("Utf16.cyc", utf16.getMemoryBlock());
    files.write("Malformed.cyc", "{ invalid JSON");
    files.write("Missing.cyc", "{\"preset\":{\"details\":[]}}");
    files.write("HeaderlessXml.cyc", "<Preset><PresetDetails name=\"XML\"/></Preset>");
    files.write("WrongExtension.txt", jsonFor(metadata));
    REQUIRE(files.root.getChildFile("Uncompressed.cyc").replaceWithText(jsonFor(metadata)));
    files.write("nested/NotRecursive.cyc", jsonFor(metadata));
    writeArchive(files.root.getChildFile("Archived.cyc"));
    const auto other = files.write("other/SameHeader.cyc", "{ invalid body", headerXml);

    const juce::StringArray roots { files.root.getFullPathName(), other.getParentDirectory().getFullPathName() };
    const auto scan = PresetCatalog::scan(roots, "cyc", presetMagic);
    REQUIRE_FALSE(scan.cancelled);
    REQUIRE(scan.rows.size() == 5);
    REQUIRE(scan.rows.getLast().getFilename() == other.getFullPathName());
    for (int row = 0; row < scan.rows.size() - 1; ++row) {
        REQUIRE(juce::File(scan.rows[row].getFilename()).getParentDirectory() == files.root);
    }

    PresetCatalog catalog;
    REQUIRE(catalog.replace(scan));
    REQUIRE(catalog.select(headered.getFullPathName()));
    REQUIRE(catalog.selected()->getName() == "Header");
    REQUIRE(catalog.selected()->getRevision() == 7);
    REQUIRE(catalog.selected()->getDateMillis() == 1000);
    REQUIRE(catalog.selected()->getModifMillis() == 2000);
    REQUIRE(catalog.selected()->getRating() == 2.5f);
    REQUIRE(catalog.selected()->getTags() == juce::StringArray { "header tag" });
    REQUIRE(catalog.select(json.getFullPathName()));
    REQUIRE(catalog.selected()->getName() == juce::String::fromUTF8(u8"Écho"));
    REQUIRE(catalog.selected()->getAuthor() == juce::String::fromUTF8(u8"Zoë"));
    REQUIRE(catalog.selected()->getRevision() == 12);
    REQUIRE(catalog.selected()->getSizeBytes() == json.getSize());
    REQUIRE(catalog.select(encoded.getFullPathName()));
    REQUIRE(catalog.selected()->getName() == juce::String::fromUTF8(u8"Écho16"));
    REQUIRE(catalog.select(defaults.getFullPathName()));
    REQUIRE(catalog.selected()->getName() == "Untitled");
    REQUIRE(catalog.selected()->getRevision() == 0);
    REQUIRE(catalog.selected()->getDateMillis() == 0);
    REQUIRE(PresetCatalog::scan(files.roots(), "", presetMagic).rows.isEmpty());
    REQUIRE(PresetCatalog::scan({ "", json.getFullPathName(),
                                files.root.getChildFile("missing").getFullPathName() },
                               "cyc", presetMagic).rows.isEmpty());
}

TEST_CASE("Browser metadata preserves Unicode across UTF-8 read boundaries and UTF-8 or UTF-16 BOMs",
          "[preset][catalog][encoding]") {
    CatalogFiles files;
    const juce::String prefix = "{\"preset\":{\"details\":{\"name\":\"";
    const auto json = juce::String::fromUTF8(
            u8R"({"preset":{"details":{"name":"Écho","author":"Zoë","tags":["Aérien"]}}})");

    for (const bool hasBom : { false, true }) {
        const auto signature = hasBom ? juce::String::fromUTF8(u8"\ufeff") : juce::String();
        // Place the first UTF-8 byte of É at the end of the reader's 16 KiB chunk.
        const int padding = 16383 - static_cast<int>(signature.getNumBytesAsUTF8() + prefix.getNumBytesAsUTF8());
        const auto body = signature + juce::String::repeatedString(" ", padding) + json;
        files.write(hasBom ? "Utf8Bom.cyc" : "Utf8.cyc", body);
    }

    const std::u16string utf16Json = u"\ufeff"
            uR"({"preset":{"details":{"name":"Écho","author":"Zoë","tags":["Aérien"]}}})";

    for (const bool bigEndian : { false, true }) {
        juce::MemoryOutputStream bytes;

        for (const char16_t unit : utf16Json) {
            if (bigEndian) {
                bytes.writeShortBigEndian(static_cast<short>(unit));
            } else {
                bytes.writeShort(static_cast<short>(unit));
            }
        }

        files.write(bigEndian ? "Utf16BE.cyc" : "Utf16LE.cyc", bytes.getMemoryBlock());
    }

    const auto unicodeHeader = juce::String::fromUTF8(
            u8R"(<PresetDetails name="Écho" author="Zoë"><Tag value="Aérien"/></PresetDetails>)");
    files.write("HeaderUnicode.cyc", "invalid document body", unicodeHeader);
    const auto scan = PresetCatalog::scan(files.roots(), "cyc", presetMagic);
    REQUIRE_FALSE(scan.cancelled);
    REQUIRE(scan.rows.size() == 5);

    for (const auto& row : scan.rows) {
        INFO(row.getFilename().toStdString());
        REQUIRE(row.getName() == juce::String::fromUTF8(u8"Écho"));
        REQUIRE(row.getAuthor() == juce::String::fromUTF8(u8"Zoë"));
        REQUIRE(row.getTags() == juce::StringArray { juce::String::fromUTF8(u8"Aérien") });
    }
}

TEST_CASE("Preset catalog shares legacy AND filtering sorting preferences and path selection",
          "[preset][catalog][selection]") {
    juce::ScopedValueSetter<int> restoreSort(DocumentDetails::sortColumn, DocumentDetails::Name);
    CatalogFiles files;
    auto alpha = details("Alpha", "Mira", "Night", { "Warm", "Pad" });
    auto beta = details("Beta", "Mira", "Other", { "Glass" });
    beta.setRating(2.0);
    const auto dismissed = details("Dismissed");
    const auto first = files.write("First.cyc", jsonFor(alpha));
    const auto second = files.write("Second.cyc", jsonFor(alpha));
    const auto third = files.write("Beta.cyc", jsonFor(beta));
    files.write("Dismissed.cyc", jsonFor(dismissed));
    const auto scan = PresetCatalog::scan(files.roots(), "cyc", presetMagic);
    PresetCatalogPreferences preferences;
    preferences.dismissed.insert(dismissed.getKey().hashCode());
    preferences.ratings[alpha.getKey().hashCode()] = 4.5f;
    PresetCatalog catalog;
    REQUIRE(catalog.replace(scan, preferences));
    REQUIRE(catalog.rows().size() == 3);
    REQUIRE(catalog.selectedRow() == 0);
    REQUIRE(catalog.select(first.getFullPathName()));
    REQUIRE(catalog.selected()->getRating() == 4.5f);
    REQUIRE(catalog.select(second.getFullPathName()));
    REQUIRE(catalog.selected()->getFilename() == second.getFullPathName());
    REQUIRE(catalog.selected()->getRating() == 4.5f);
    REQUIRE(catalog.selected()->getTags() == alpha.getTags());

    catalog.setSearch("mIrA wArM");
    REQUIRE(catalog.rows().size() == 2);
    REQUIRE(catalog.selectedRow() == 0);
    catalog.setSearch("night alpha");
    REQUIRE(catalog.rows().size() == 2);
    catalog.setSearch("Mira glass");
    REQUIRE(catalog.rows().size() == 1);
    REQUIRE(catalog.selected()->getFilename() == third.getFullPathName());
    catalog.setSearch("Mira impossible");
    REQUIRE(catalog.rows().isEmpty());
    REQUIRE(catalog.selected() == nullptr);
    REQUIRE(catalog.adjacent(1) == nullptr);
    catalog.setSearch(" impossible");
    REQUIRE(catalog.rows().size() == 3);

    DataCollection collection(scan);
    collection.filterItems({ "", "impossible" }, PresetCatalog::containsString);
    REQUIRE(collection.getFilteredItems().size() == scan.rows.size());
    collection.filterItems({ "Mira", "Warm" }, PresetCatalog::containsString);
    REQUIRE(collection.getFilteredItems().size() == 2);
    collection.setSortDirection(true);
    collection.filterItems({}, PresetCatalog::containsString);
    REQUIRE(collection.selectedItem()->getName() == "Dismissed");

    DocumentDetails::setSortColumn(DocumentDetails::Author);
    catalog.setSort(DocumentDetails::Rating, true);
    REQUIRE(catalog.selected()->getRating() == 4.5f);
    catalog.setSort(DocumentDetails::Name, true);
    REQUIRE(catalog.selected()->getName() == "Beta");
    REQUIRE(DocumentDetails::sortColumn == DocumentDetails::Author);
    catalog.setSort(DocumentDetails::Name, false);
    REQUIRE(catalog.selected()->getName() == "Alpha");
    REQUIRE(catalog.select(catalog.rows().size() - 1));
    REQUIRE(catalog.adjacent(1) == &catalog.rows().getReference(0));
    REQUIRE(catalog.adjacent(-1) == &catalog.rows().getReference(catalog.rows().size() - 1));
    REQUIRE(catalog.select(0));
    catalog.setSearch("");
    REQUIRE(catalog.selectedRow() == 0);
    REQUIRE_FALSE(catalog.select("not a catalog path"));
    REQUIRE(catalog.selected() == nullptr);
    REQUIRE(catalog.adjacent(1) == &catalog.rows().getReference(0));
    REQUIRE_FALSE(PresetCatalog::activatesColumn(6));
    REQUIRE(PresetCatalog::activatesColumn(DocumentDetails::Name));
    REQUIRE(PresetCatalog::activatesColumn(DocumentDetails::Rating));
}

TEST_CASE("Explicit document comparisons retain every legacy branch including tags and sample pitch",
          "[preset][catalog][sort]") {
    auto low = details("alpha", "Charlie", "Echo", { "a", "z" });
    auto high = details("Beta", "delta", "Foxtrot", { "b", "a" });
    low.setRating(1.25);
    high.setRating(3.5);
    low.setRevision(1);
    high.setRevision(2);
    low.setDateMillis(100);
    high.setDateMillis(200);
    low.setModifiedMillis(300);
    high.setModifiedMillis(400);
    low.setSizeBytes(10);
    high.setSizeBytes(20);
    low.setProductVersion(1.25);
    high.setProductVersion(2.0);
    juce::ScopedValueSetter<int> restoreSort(DocumentDetails::sortColumn, DocumentDetails::Name);
    const DocumentDetails::DocumentColumn columns[] {
        DocumentDetails::Name, DocumentDetails::Author, DocumentDetails::Pack, DocumentDetails::Rating,
        DocumentDetails::Revision, DocumentDetails::Date, DocumentDetails::Modified, DocumentDetails::Size,
        DocumentDetails::Version, DocumentDetails::Tag
    };
    for (const auto column : columns) {
        INFO("column=" << column);
        DocumentDetails::setSortColumn(column);
        REQUIRE(low.lessThan(high, column));
        REQUIRE_FALSE(high.lessThan(low, column));
        REQUIRE(low < high);
        REQUIRE_FALSE(high < low);
    }
    for (const auto column : { DocumentDetails::UploadCol, DocumentDetails::DismissCol, DocumentDetails::NumColumns }) {
        REQUIRE_FALSE(low.lessThan(high, column));
        REQUIRE_FALSE(high.lessThan(low, column));
    }
    high.setTags({ "a", "a" });
    REQUIRE_FALSE(low.lessThan(high, DocumentDetails::Tag));
    REQUIRE_FALSE(high.lessThan(low, DocumentDetails::Tag));
    high.setTags({});
    REQUIRE(low.lessThan(high, DocumentDetails::Tag));
    REQUIRE_FALSE(high.lessThan(low, DocumentDetails::Tag));
    low.setTags({});
    REQUIRE(low.lessThan(high, DocumentDetails::Tag));
    high.setName("ALPHA");
    REQUIRE_FALSE(low.lessThan(high, DocumentDetails::Name));
    REQUIRE_FALSE(high.lessThan(low, DocumentDetails::Name));
    REQUIRE_FALSE(low.lessThan(high, DocumentDetails::Tag));
    low.setRating(1.0);
    high.setRating(1.0 + 1.0e-10);
    REQUIRE_FALSE(low.lessThan(high, DocumentDetails::Rating));
    low.setName("Piano G2");
    high.setName("Piano C3");
    low.setIsWave(true);
    high.setIsWave(true);
    REQUIRE(low.lessThan(high, DocumentDetails::Name));
    REQUIRE_FALSE(high.lessThan(low, DocumentDetails::Name));
    DocumentDetails::setSortColumn(DocumentDetails::Name);
    REQUIRE(low < high);
}

TEST_CASE("Worker scans own metadata and cancelled scans cannot replace the active catalog",
          "[preset][catalog][worker][cancellation]") {
    CatalogFiles files;
    for (int index = 0; index < 5; ++index) {
        files.write("Worker" + juce::String(index) + ".cyc", "invalid document body", headerXml);
    }
    PresetCatalog catalog;
    REQUIRE(catalog.replace(PresetCatalog::scan(files.roots(), "cyc", presetMagic)));
    catalog.setSearch("header");
    catalog.setSort(DocumentDetails::Date, true);
    REQUIRE(catalog.select(3));
    const auto selectedPath = catalog.selected()->getFilename();
    std::atomic<int> checks { 0 };
    auto worker = std::async(std::launch::async, [roots = files.roots(), &checks] {
        return PresetCatalog::scan(roots, "cyc", presetMagic, [&checks] { return ++checks >= 10; });
    });
    auto cancelled = worker.get();
    REQUIRE(cancelled.cancelled);
    REQUIRE(cancelled.rows.isEmpty());
    REQUIRE_FALSE(catalog.replace(std::move(cancelled)));
    REQUIRE(catalog.rows().size() == 5);
    REQUIRE(catalog.selected()->getFilename() == selectedPath);

    const auto longJson = juce::String::repeatedString(" ", 100000) + jsonFor(details("Large"));
    const auto large = files.write("Large.cyc", longJson);
    DocumentDetails unused;
    int chunkChecks = 0;
    REQUIRE_FALSE(PresetFileReader::readDetails(large, unused, presetMagic, [&chunkChecks] {
        return ++chunkChecks >= 4;
    }));
    auto completed = std::async(std::launch::async, [roots = files.roots()] {
        return PresetCatalog::scan(roots, "cyc", presetMagic);
    }).get();
    REQUIRE_FALSE(completed.cancelled);
    REQUIRE(completed.rows.size() == 6);
    REQUIRE(files.root.deleteRecursively());
    catalog.setSearch("");
    REQUIRE(catalog.replace(std::move(completed)));
    REQUIRE(catalog.rows().size() == 6);
    REQUIRE(catalog.select(large.getFullPathName()));
    REQUIRE(catalog.selected()->getName() == "Large");
}
