#include <functional>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CyclePresetFileCommands.h"
#include "../Directories.h"

namespace {

using Commands = CyclePresetFileCommands;

struct Fixture {
    Fixture() : directory(juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getNonexistentChildFile("cycle-preset-saving", {}, false)) {
        engine.initialiseCold(1);
        engine.constructDirectories();
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(document().open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/SimpleBass.cyc"));
    }
    ~Fixture() { directory.deleteRecursively(); }

    Document& document() { return engine.repository().get<Document>("Document"); }
    Settings& settings() { return engine.repository().get<Settings>("Settings"); }
    Commands& commands() { return engine.repository().get<Commands>("CyclePresetFileCommands"); }

    ColdBootstrapProof::PrivateHome home;
    CycleEngineBootstrap engine;
    juce::File directory;
};

class SerializationEvent final : public Savable {
public:
    void writeXML(juce::XmlElement*) const override {}
    bool readXML(const juce::XmlElement*) override { return false; }
    juce::var writeJSON() const override {
        event();
        return {};
    }
    std::function<void()> event;
};

}

TEST_CASE("Original SaveAs metadata and registered sections roundtrip before Save reuses the accepted path",
          "[cycle][preset-file-command][save]") {
    juce::ScopedJuceInitialiser_GUI events;
    Fixture fixture;
    auto& document = fixture.document();
    auto& commands = fixture.commands();
    fixture.settings().setProperty("AuthorAlias", "New Author");
    document.getDetails().setAuthor("Factory Author");
    document.getDetails().setPack("Factory");
    const auto originalPath = commands.currentPath();
    const auto originalDetails = juce::JSON::toString(document.getDetails().writeJSON());
    const auto defaults = commands.saveAsDefaults();
    REQUIRE(defaults.details.getAuthor() == "Factory Author, New Author");
    REQUIRE(defaults.details.getPack() == "none");
    REQUIRE(defaults.initialFile.getFileName() == document.getDetails().getName());
    REQUIRE(commands.currentPath() == originalPath);
    REQUIRE(juce::JSON::toString(document.getDetails().writeJSON()) == originalDetails);
    const auto source = document.exportPresetJSON();
    const auto before = MeshOperationDiagnostics::counts();
    const auto earliestDate = juce::Time::currentTimeMillis();
    const Commands::Request request { fixture.directory.getChildFile("My preset"), "", "A Pack",
                                      " Warm. , BRIGHT\t,Wide Space ", {} };

    const auto saved = commands.saveAs(defaults, request);
    REQUIRE(saved);
    REQUIRE(saved.receipt.has_value());
    REQUIRE(saved.receipt->source.identity == defaults.context.identity);
    REQUIRE(saved.receipt->source.file == defaults.context.file);
    REQUIRE(saved.receipt->saved.file == saved.file);
    REQUIRE(saved.receipt->saved.identity != saved.receipt->source.identity);
    REQUIRE(commands.isCurrent(saved.receipt->saved));
    REQUIRE_FALSE(commands.isCurrent(saved.receipt->source));
    REQUIRE(saved.newFile);
    REQUIRE(saved.file == fixture.directory.getChildFile("My preset.cyc"));
    REQUIRE(document.currentFile() == saved.file);
    REQUIRE(document.getDetails().getName() == "My preset");
    REQUIRE(document.getDetails().getAuthor() == "Anonymous");
    REQUIRE(document.getDetails().getPack() == "A Pack");
    REQUIRE(document.getDetails().getTags() == juce::StringArray { "warm", "bright", "widespace" });
    REQUIRE(document.getDetails().getRevision() == 0);
    REQUIRE(document.getDetails().getDateMillis() >= earliestDate);
    const auto work = MeshOperationDiagnostics::counts();
    REQUIRE(work.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(work.vertexCopies == before.vertexCopies);
    REQUIRE(work.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE_FALSE(fixture.engine.hasGraphicRasterizers());
    const auto root = PresetFileReader::read(saved.file.getFullPathName(), static_cast<int>(0xc0dedbad));
    const auto persisted = PresetJson::property(root, "preset");
    const auto current = PresetJson::property(source, "preset");
    for (const auto* section : { "meshLibrary", "settings", "oscControls", "effects", "modMatrix",
                                 "guideCurveProps", "morphPanel", "multisample", "mainPanel" }) {
        CAPTURE(section);
        REQUIRE(juce::JSON::toString(PresetJson::property(persisted, section), true)
                == juce::JSON::toString(PresetJson::property(current, section), true));
    }
    document.getDetails().setName("Changed before Save");
    const auto second = commands.saveCurrent(commands.capture());
    REQUIRE(second);
    REQUIRE(second.receipt.has_value());
    REQUIRE(second.receipt->source.identity == saved.receipt->saved.identity);
    REQUIRE(second.receipt->source.file == saved.file);
    REQUIRE(second.receipt->saved.file == saved.file);
    REQUIRE(second.receipt->saved.identity != second.receipt->source.identity);
    REQUIRE(commands.isCurrent(second.receipt->saved));
    REQUIRE_FALSE(second.newFile);
    REQUIRE(second.file == saved.file);
    REQUIRE(document.open(saved.file.getFullPathName()));
    REQUIRE(document.getDetails().getName() == "Changed before Save");
}

TEST_CASE("Preset file commands preserve original alias policy and require approval for the final suffixed destination",
          "[cycle][preset-file-command][overwrite]") {
    juce::ScopedJuceInitialiser_GUI events;
    Fixture fixture;
    auto& commands = fixture.commands();
    auto& document = fixture.document();
    document.getDetails().setAuthor("Existing Author");
    document.getDetails().setPack("Factory");
    fixture.settings().setProperty("AuthorAlias", "Daven");
    auto defaults = commands.saveAsDefaults();
    REQUIRE(defaults.details.getAuthor() == "Existing Author");
    REQUIRE(defaults.details.getPack() == "Factory");
    fixture.settings().setProperty("AuthorAlias", "existing author");
    REQUIRE(commands.saveAsDefaults().details.getAuthor() == "Existing Author");
    fixture.settings().setProperty("AuthorAlias", "A User");
    document.getDetails().setAuthor("Anonymous");
    REQUIRE(commands.saveAsDefaults().details.getAuthor() == "A User");

    const auto target = fixture.directory.getChildFile("Existing.cyc");
    REQUIRE(target.replaceWithText("existing content"));
    defaults = commands.saveAsDefaults();
    const auto context = commands.capture();
    Commands::Request request { target.withFileExtension(juce::String()), "Author", "Pack", "tag", {} };
    request.overwriteApproved = request.selectedFile;
    const auto refused = commands.saveAs(defaults, request);
    REQUIRE_FALSE(refused.receipt.has_value());
    REQUIRE(refused.status == Commands::Result::Status::NeedsOverwrite);
    REQUIRE(refused.file == target);
    REQUIRE(target.loadFileAsString() == "existing content");
    REQUIRE(document.isCurrentFileContext(context));
    request.overwriteApproved = target;
    REQUIRE(commands.saveAs(defaults, request));
    REQUIRE(document.currentFile() == target);
    const auto stale = commands.saveAs(defaults, request);
    REQUIRE(stale.status == Commands::Result::Status::Stale);
    REQUIRE_FALSE(stale.receipt.has_value());

    const auto empty = fixture.directory.getChildFile("Empty.cyc");
    REQUIRE(document.saveToFile(empty, document.getDetails()));
    REQUIRE_FALSE(commands.canSaveOverCurrent());
    const auto needsSaveAs = commands.saveCurrent(commands.capture());
    REQUIRE(needsSaveAs.status == Commands::Result::Status::NeedsSaveAs);
    REQUIRE_FALSE(needsSaveAs.receipt.has_value());
}

TEST_CASE("Failed SaveAs and document replacement during serialization cannot replace bytes or adopt staged metadata",
          "[cycle][preset-file-command][failure][stale]") {
    juce::ScopedJuceInitialiser_GUI events;
    Fixture fixture;
    auto& commands = fixture.commands();
    auto& document = fixture.document();
    const auto context = commands.capture();
    const auto original = juce::JSON::toString(document.getDetails().writeJSON());
    const auto blocker = fixture.directory.getChildFile("not a directory");
    REQUIRE(blocker.replaceWithText("blocker"));
    Commands::Request request { blocker.getChildFile("Failure.cyc"), "Author", "Pack", "tag", {} };
    auto defaults = commands.saveAsDefaults();
    const auto failed = commands.saveAs(defaults, request);
    REQUIRE(failed.status == Commands::Result::Status::Failed);
    REQUIRE_FALSE(failed.receipt.has_value());
    REQUIRE(failed.error.isNotEmpty());
    REQUIRE(document.isCurrentFileContext(context));
    REQUIRE(juce::JSON::toString(document.getDetails().writeJSON()) == original);

    const auto target = fixture.directory.getChildFile("Keep.cyc");
    REQUIRE(target.replaceWithText("keep destination"));
    request.selectedFile = target;
    request.overwriteApproved = target;
    SerializationEvent redirect;
    bool redirected {};
    redirect.event = [&] {
        if (!redirected) {
            redirected = true;
            REQUIRE(document.open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
        }
    };
    document.bindSection(redirect, redirect, "saveEvent", "SaveEvent");
    document.registerSavable(&redirect);
    const auto stale = commands.saveAs(defaults, request);
    document.unbindSection(redirect);
    REQUIRE(redirected);
    REQUIRE(stale.status == Commands::Result::Status::Stale);
    REQUIRE_FALSE(stale.receipt.has_value());
    REQUIRE(stale.file == target);
    REQUIRE(target.loadFileAsString() == "keep destination");
    REQUIRE(document.currentFile().getFileName() == "Cello.cyc");
    REQUIRE(document.getDetails().getName() != "Keep");
    REQUIRE_FALSE(fixture.engine.hasGraphicRasterizers());
}

TEST_CASE("Factory Empty fallback preserves every exact directory override without broad case matching",
          "[cycle][preset-file-command][factory-empty]") {
    juce::ScopedJuceInitialiser_GUI events;
    Fixture fixture;
    auto& commands = fixture.commands();
    auto& directories = fixture.engine.repository().get<Directories>("Directories");
    const auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    const auto lower = juce::File(directories.getPresetDir()).getChildFile("empty.cyc");
    const auto upperOverride = juce::File(directories.getUserPresetDir()).getChildFile("Empty.cyc");
    REQUIRE(lower.isAChildOf(home));
    REQUIRE(upperOverride.isAChildOf(home));
    const auto asset = juce::File(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/empty.cyc");
    REQUIRE(asset.copyFileTo(lower));
    REQUIRE(asset.copyFileTo(upperOverride));
    const auto before = MeshOperationDiagnostics::counts();
    const auto firstExact = lower.getSiblingFile("Empty.cyc");
    const auto exact = firstExact.existsAsFile() ? firstExact : upperOverride;
    REQUIRE(commands.findFactoryPresetFile("Empty") == exact);
    REQUIRE(commands.factoryEmptyFile() == exact);
    REQUIRE(commands.findFactoryPresetFile("empty") == lower);
    REQUIRE(upperOverride.deleteFile());
    REQUIRE(commands.factoryEmptyFile() == (firstExact.existsAsFile() ? firstExact : lower));
    const auto mixed = lower.getSiblingFile("eMpTy.cyc");
    REQUIRE(commands.findFactoryPresetFile("eMpTy") == (mixed.existsAsFile() ? mixed : juce::File()));
    const auto unrelated = juce::File(directories.getPresetDir()).getChildFile("unrelated.cyc");
    REQUIRE(asset.copyFileTo(unrelated));
    const auto unrelatedUpper = unrelated.getSiblingFile("Unrelated.cyc");
    REQUIRE(commands.findFactoryPresetFile("Unrelated") == (unrelatedUpper.existsAsFile() ? unrelatedUpper : juce::File()));
    REQUIRE(commands.findFactoryPresetFile("unrelated") == unrelated);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.xmlWrites == before.xmlWrites);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE_FALSE(fixture.engine.hasGraphicRasterizers());
}
