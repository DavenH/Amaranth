#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>

#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../WaveformViewState.h"
#include "../../Util/CycleEnums.h"

TEST_CASE("Waterfall changes the original global view flag without changing preset state and survives real preset replacement",
          "[cycle][waveform-view-state][global][lifecycle]") {
    ColdBootstrapProof::PrivateHome home;
    juce::ScopedJuceInitialiser_GUI events;
    CycleEngineBootstrap engine;
    engine.initialiseCold(1);
    auto& repo = engine.repository();
    auto& settings = repo.get<Settings>("Settings");
    auto& watcher = repo.get<EditWatcher>("EditWatcher");
    auto& document = repo.get<Document>("Document");
    const juce::File presets(juce::String(CYCLE_SOURCE_DIR) + "/content/presets");
    REQUIRE(document.open(presets.getChildFile("SimpleBass.cyc").getFullPathName()));
    const auto presetSettings = juce::JSON::toString(settings.writeJSON(), true);
    const auto guidePreparations = engine.guideRuntime().preparationCount();
    const bool dirty = watcher.getHaveEdited();
    const bool canUndo = watcher.getUndoManager().canUndo();
    const bool canRedo = watcher.getUndoManager().canRedo();
    WaveformViewState view(repo);

    REQUIRE_FALSE(view.waterfallEnabled());
    REQUIRE(view.setWaterfall(true));
    REQUIRE(settings.getGlobalSettingValue(AppSettings::Waterfall) == 1);
    REQUIRE_FALSE(view.setWaterfall(true));
    REQUIRE(juce::JSON::toString(settings.writeJSON(), true) == presetSettings);
    REQUIRE(watcher.getHaveEdited() == dirty);
    REQUIRE(watcher.getUndoManager().canUndo() == canUndo);
    REQUIRE(watcher.getUndoManager().canRedo() == canRedo);
    REQUIRE(engine.guideRuntime().preparationCount() == guidePreparations);
    REQUIRE_FALSE(engine.hasGraphicRasterizers());

    REQUIRE(document.open(presets.getChildFile("Cello.cyc").getFullPathName()));
    REQUIRE(WaveformViewState(repo).waterfallEnabled());
    const bool restoredDirty = watcher.getHaveEdited();
    const bool restoredUndo = watcher.getUndoManager().canUndo();
    const bool restoredRedo = watcher.getUndoManager().canRedo();
    REQUIRE(view.setWaterfall(false));
    REQUIRE(settings.getGlobalSettingValue(AppSettings::Waterfall) == 0);
    REQUIRE_FALSE(view.setWaterfall(false));
    REQUIRE(watcher.getHaveEdited() == restoredDirty);
    REQUIRE(watcher.getUndoManager().canUndo() == restoredUndo);
    REQUIRE(watcher.getUndoManager().canRedo() == restoredRedo);
    REQUIRE_FALSE(engine.hasGraphicRasterizers());
}
