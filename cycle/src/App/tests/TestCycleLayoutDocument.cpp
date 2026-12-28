#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Doc/PresetMigrator.h>
#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayoutDocument.h"

namespace {

class Changes final : public CycleLayoutDocument::Listener {
public:
    void layoutRatiosChanged(const CycleLayoutDocument::Change& change) override {
        values.push_back(change);
    }

    std::vector<CycleLayoutDocument::Change> values;
};

void requireRatios(const CycleLayout::Ratios& actual, const CycleLayout::Ratios& expected) {
    for (std::size_t index = 0; index < CycleLayout::draggerCount; ++index) {
        const auto member = CycleLayout::draggerBinding(static_cast<CycleLayout::Dragger>(index)).ratio;
        CAPTURE(index);
        REQUIRE(actual.*member == expected.*member);
    }
}

void loadRoot(Document& document, const juce::var& root) {
    juce::MemoryOutputStream compressed;
    {
        juce::GZIPCompressorOutputStream compressor(&compressed, 5);
        REQUIRE(compressor.writeText(juce::JSON::toString(root), false, false, nullptr));
    }
    juce::MemoryInputStream input(compressed.getData(), compressed.getDataSize(), false);
    REQUIRE(document.open(&input));
}

}

TEST_CASE("Persisted layout moves remain clean constant-size facts and survive a real cold document save and reopen",
          "[cycle][layout-document][cold][persistence]") {
    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
    engine.initialiseCold(1);
    auto& repository = engine.repository();
    auto& document = repository.get<Document>("Document");
    auto& watcher = repository.get<EditWatcher>("EditWatcher");
    auto& layout = engine.layoutDocument();
    REQUIRE(document.open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/SimpleBass.cyc"));
    Changes changes;
    auto subscription = layout.subscribe(changes);
    const bool dirty = watcher.getHaveEdited();
    const bool canUndo = watcher.getUndoManager().canUndo();
    const bool canRedo = watcher.getUndoManager().canRedo();
    const auto guides = engine.guideRuntime().preparationCount();
    const auto work = MeshOperationDiagnostics::counts();

    REQUIRE(layout.setPortion(CycleLayout::Dragger::cv_wholeDragger, 0.27f));
    REQUIRE(layout.setPortion(CycleLayout::Dragger::cv_wholeDragger, 0.46f));
    // PanelPair constrains pixel placement, while its requested ratio remains unrestricted.
    REQUIRE(layout.setPortion(CycleLayout::Dragger::xv_wholeDragger, 1.12f));
    REQUIRE_FALSE(layout.setPortion(CycleLayout::Dragger::xv_wholeDragger, 1.12f));
    REQUIRE(changes.values.size() == 3);
    REQUIRE(changes.values[0].dragger == CycleLayout::Dragger::cv_wholeDragger);
    REQUIRE_FALSE(changes.values[0].fromRestore);
    REQUIRE(changes.values[1].generation > changes.values[0].generation);
    REQUIRE(changes.values[0].ratios.cv_wholePortion == 0.27f);
    const auto movedWork = MeshOperationDiagnostics::counts();
    REQUIRE(movedWork.deepMeshCopies == work.deepMeshCopies);
    REQUIRE(movedWork.vertexCopies == work.vertexCopies);
    REQUIRE(movedWork.ownerEntriesCopied == work.ownerEntriesCopied);
    REQUIRE(movedWork.jsonWrites == work.jsonWrites);
    REQUIRE(movedWork.xmlWrites == work.xmlWrites);
    REQUIRE(engine.guideRuntime().preparationCount() == guides);
    REQUIRE_FALSE(engine.hasGraphicRasterizers());
    REQUIRE(watcher.getHaveEdited() == dirty);
    REQUIRE(watcher.getUndoManager().canUndo() == canUndo);
    REQUIRE(watcher.getUndoManager().canRedo() == canRedo);

    const auto saved = layout.ratios();
    const auto section = document.exportSavableJSON("MainPanel");
    REQUIRE(section.getDynamicObject() != nullptr);
    REQUIRE(juce::JSON::toString(section) == juce::JSON::toString(layout.writeJSON()));
    juce::MemoryOutputStream bytes;
    document.save(&bytes);
    REQUIRE(layout.setPortion(CycleLayout::Dragger::cv_wholeDragger, 0.71f));
    const auto beforeRestore = changes.values.size();
    juce::MemoryInputStream input(bytes.getData(), bytes.getDataSize(), false);
    REQUIRE(document.open(&input));
    requireRatios(layout.ratios(), saved);
    REQUIRE(changes.values.size() == beforeRestore + 1);
    REQUIRE(changes.values.back().fromRestore);

    auto missingLayout = document.exportPresetJSON();
    auto* preset = missingLayout["preset"].getDynamicObject();
    REQUIRE(preset != nullptr);
    preset->removeProperty("mainPanel");
    const auto beforeMissing = changes.values.size();
    loadRoot(document, missingLayout);
    requireRatios(layout.ratios(), saved);
    // Even absent sections announce a load boundary so held splitter gestures retire.
    REQUIRE(changes.values.size() == beforeMissing + 1);
    REQUIRE(changes.values.back().fromRestore);
    REQUIRE_FALSE(engine.hasGraphicRasterizers());
}

TEST_CASE("Layout XML retains the original direct-reader key while normal legacy migration restores all nine ratios",
          "[cycle][layout-document][codec]") {
    SingletonRepo repository;
    Document document(&repository);
    CycleLayoutDocument layout(&repository, document);
    for (std::size_t index = 0; index < CycleLayout::draggerCount; ++index) {
        REQUIRE(layout.setPortion(static_cast<CycleLayout::Dragger>(index), 0.13f + 0.07f * float(index)));
    }
    const auto saved = layout.ratios();
    juce::XmlElement legacy("Preset");
    layout.writeXML(&legacy);
    const auto* section = legacy.getChildByName("MainPanel");
    REQUIRE(section != nullptr);
    REQUIRE(section->hasAttribute("CV_EnvSpectDragger"));
    REQUIRE_FALSE(section->hasAttribute("CV_SurfEnvDragger"));

    REQUIRE(layout.setPortion(CycleLayout::Dragger::cv_envSpectDragger, 0.91f));
    REQUIRE(layout.readXML(&legacy));
    REQUIRE(layout.ratios().cv_surfEnvPortion == 0.91f);
    const auto normalized = PresetMigrator::migrateXmlToCurrentJson(&legacy, document.getDetails());
    REQUIRE(layout.readJSON(normalized["preset"]["mainPanel"]));
    requireRatios(layout.ratios(), saved);
    REQUIRE_FALSE(layout.readJSON(juce::var()));
    requireRatios(layout.ratios(), saved);
}
