#include <functional>
#include <stdexcept>

#include <catch2/catch_test_macros.hpp>

#include "../src/App/AppConstants.h"
#include "../src/App/Doc/Document.h"
#include "../src/App/Doc/PresetJson.h"
#include "../src/App/SingletonRepo.h"
#include "../src/UI/IConsole.h"

namespace {

constexpr int presetMagic = static_cast<int>(0xc0dedbad);

class Console final : public IConsole {
public:
    explicit Console(SingletonRepo& repository) : IConsole(&repository, "SaveTestConsole") {}
    void write(const juce::String&, int) override { ++messages; }
    void setKeys(const juce::String&) override {}
    void setMouseUsage(const MouseUsage&) override {}
    void reset() override {}
    int messages {};
};

class Section final : public Savable {
public:
    void writeXML(juce::XmlElement*) const override {}
    bool readXML(const juce::XmlElement*) override { return false; }
    juce::var writeJSON() const override {
        ++writes;
        if (onWrite) {
            onWrite();
        }
        if (rejectWrite) {
            throw std::runtime_error("registered section refused serialization");
        }
        auto object = PresetJson::object();
        object->setProperty("value", value);
        return PresetJson::toVar(object);
    }
    bool readJSON(const juce::var& object) override {
        value = PresetJson::intProperty(object, "value");
        return true;
    }

    int value { 17 };
    mutable int writes {};
    bool rejectWrite {};
    std::function<void()> onWrite;
};

class WritableDocument final : public Document {
public:
    using Document::Document;
    using Document::writeChecked;
};

class FailingOutput final : public juce::OutputStream {
public:
    explicit FailingOutput(std::size_t limit) : limit(limit) {}
    void flush() override {}
    juce::int64 getPosition() override { return output.getPosition(); }
    bool setPosition(juce::int64 position) override { return output.setPosition(position); }
    bool write(const void* data, std::size_t size) override {
        return static_cast<std::size_t>(getPosition()) + size <= limit && output.write(data, size);
    }

private:
    std::size_t limit;
    juce::MemoryOutputStream output;
};

struct Fixture {
    Fixture() : constants(&repository), console(repository), document(&repository),
                directory(juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getNonexistentChildFile("document-saving", {}, false)) {
        repository.addExternal(&constants);
        repository.setConsole(&console);
        constants.setConstant(Constants::DocMagicCode, presetMagic);
        document.bindSection(section, section, "testSection", "SaveTestSection");
        document.registerSavable(&section);
        REQUIRE(directory.createDirectory().wasOk());
    }
    ~Fixture() { directory.deleteRecursively(); }

    SingletonRepo repository;
    AppConstants constants;
    Console console;
    WritableDocument document;
    Section section;
    juce::File directory;
};

}

TEST_CASE("Document staged save persists the sole registered codec and adopts metadata only after replacement",
          "[document][preset-save]") {
    Fixture fixture;
    auto& document = fixture.document;
    const auto target = fixture.directory.getChildFile("Saved.cyc");
    REQUIRE(target.replaceWithText("original destination"));
    const auto context = document.captureFileContext();
    DocumentDetails proposed(document.getDetails());
    proposed.setName("Saved preset");
    proposed.setAuthor("A test author");
    proposed.setRevision(12);
    proposed.setDateMillis(1234);

    auto staged = document.stageSave(target, proposed);
    REQUIRE(staged.result.status == Document::SaveResult::Status::Prepared);
    REQUIRE(target.loadFileAsString() == "original destination");
    REQUIRE(document.getDetails().getName() == "Untitled");
    REQUIRE(document.isCurrentFileContext(context));
    REQUIRE(fixture.section.writes == 1);
    REQUIRE(document.commitSave(std::move(staged)));
    REQUIRE_FALSE(document.isCurrentFileContext(context));
    REQUIRE(document.currentFile() == target);
    REQUIRE(document.getDetails().getName() == proposed.getName());
    REQUIRE(document.getDetails().getFilename() == target.getFullPathName());

    std::unique_ptr<juce::InputStream> input(target.createInputStream());
    REQUIRE(input != nullptr);
    DocumentDetails header;
    REQUIRE(Document::readHeader(input.get(), header, presetMagic));
    REQUIRE(input->getPosition() == Document::headerSizeBytes);
    const auto root = PresetFileReader::read(target.getFullPathName(), presetMagic);
    REQUIRE(PresetJson::intProperty(root, "schemaVersion") == 2);
    const auto preset = PresetJson::property(root, "preset");
    const auto details = PresetJson::property(preset, "details");
    REQUIRE(PresetJson::stringProperty(details, "name") == proposed.getName());
    REQUIRE(PresetJson::intProperty(details, "revision") == 12);
    REQUIRE(PresetJson::intProperty(PresetJson::property(preset, "testSection"), "value") == 17);
    fixture.section.value = 99;
    REQUIRE(document.open(target.getFullPathName()));
    REQUIRE(fixture.section.value == 17);
}

TEST_CASE("Document failed creation and serialization preserve the destination and live document",
          "[document][preset-save][failure]") {
    Fixture fixture;
    auto& document = fixture.document;
    const auto target = fixture.directory.getChildFile("Keep.cyc");
    REQUIRE(target.replaceWithText("keep these bytes"));
    const auto context = document.captureFileContext();
    DocumentDetails proposed(document.getDetails());
    proposed.setName("Must not become current");

    fixture.section.rejectWrite = true;
    auto failed = document.saveToFile(target, proposed);
    REQUIRE(failed.status == Document::SaveResult::Status::WriteFailed);
    REQUIRE(failed.error.isNotEmpty());
    REQUIRE(target.loadFileAsString() == "keep these bytes");
    REQUIRE(document.getDetails().getName() == "Untitled");
    REQUIRE(document.isCurrentFileContext(context));

    fixture.section.rejectWrite = false;
    const auto blocker = fixture.directory.getChildFile("not a directory");
    REQUIRE(blocker.replaceWithText("blocker"));
    failed = document.saveToFile(blocker.getChildFile("No.cyc"), proposed);
    REQUIRE(failed.status == Document::SaveResult::Status::CreateFailed);
    REQUIRE(document.isCurrentFileContext(context));
    REQUIRE(document.currentFile() == juce::File());
    REQUIRE(target.loadFileAsString() == "keep these bytes");
    REQUIRE_FALSE(Document::saveHeader(nullptr, proposed, presetMagic));

    juce::MemoryOutputStream complete;
    REQUIRE(document.writeChecked(complete, proposed));
    const auto size = complete.getDataSize();
    REQUIRE(size > static_cast<std::size_t>(Document::headerSizeBytes));
    for (const auto limit : { std::size_t(0), std::size_t(Document::headerSizeBytes), size - 1 }) {
        CAPTURE(limit);
        FailingOutput output(limit);
        REQUIRE_FALSE(document.writeChecked(output, proposed));
    }
}

TEST_CASE("Document rejects a staged save after another document is accepted",
          "[document][preset-save][stale]") {
    Fixture fixture;
    auto& document = fixture.document;
    const auto other = fixture.directory.getChildFile("Other.cyc");
    DocumentDetails otherDetails;
    otherDetails.setName("Other document");
    REQUIRE(document.saveToFile(other, otherDetails));
    const auto target = fixture.directory.getChildFile("Keep.cyc");
    REQUIRE(target.replaceWithText("keep destination"));
    auto staged = document.stageSave(target, document.getDetails());
    REQUIRE(staged.result.status == Document::SaveResult::Status::Prepared);
    REQUIRE(document.open(other.getFullPathName()));
    const auto accepted = document.captureFileContext();

    REQUIRE(document.commitSave(std::move(staged)).status == Document::SaveResult::Status::Stale);
    REQUIRE(target.loadFileAsString() == "keep destination");
    REQUIRE(document.currentFile() == other);
    REQUIRE(document.isCurrentFileContext(accepted));
}

TEST_CASE("Document trusts the decoded input path and never serialized filename metadata",
          "[document][preset-save][file-reader]") {
    Fixture fixture;
    auto& document = fixture.document;
    const auto actual = fixture.directory.getChildFile("Actual.cyc");
    const auto forged = fixture.directory.getChildFile("Untrusted.cyc");
    document.getDetails().setFilename(forged.getFullPathName());
    juce::MemoryOutputStream bytes;
    document.save(&bytes);
    REQUIRE(actual.replaceWithData(bytes.getData(), bytes.getDataSize()));
    auto decoded = PresetFileReader::readDetached(actual.getFullPathName(), document.getDetails(), presetMagic);
    REQUIRE(decoded.has_value());
    REQUIRE(document.applyDecoded(std::move(*decoded)));
    REQUIRE(document.currentFile() == actual);
    REQUIRE(document.getDetails().getFilename() == forged.getFullPathName());

    const auto accepted = document.captureFileContext();
    REQUIRE_FALSE(document.open(fixture.directory.getChildFile("Missing.cyc").getFullPathName()));
    REQUIRE(document.isCurrentFileContext(accepted));
    juce::MemoryInputStream input(bytes.getData(), bytes.getDataSize(), false);
    REQUIRE(document.open(&input));
    REQUIRE(document.currentFile() == juce::File());
    REQUIRE_FALSE(document.isCurrentFileContext(accepted));
}
