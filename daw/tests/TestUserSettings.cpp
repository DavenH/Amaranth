#include <catch2/catch_test_macros.hpp>

#include "UserSettings.h"

TEST_CASE("Strata migrates local settings without overwriting newer files", "[daw][settings]") {
    juce::TemporaryFile home;
    const auto appData = home.getFile();
    const auto legacy = appData.getChildFile("Amaranth DAW");
  #if JUCE_MAC
    const auto target = appData.getChildFile("Application Support/Strata");
  #else
    const auto target = appData.getChildFile("Strata");
  #endif
    REQUIRE(legacy.createDirectory().wasOk());
    REQUIRE(legacy.getChildFile("plugins.xml").replaceWithText("catalog"));
    REQUIRE(legacy.getChildFile("recent.theme").replaceWithText("Fold"));

    SECTION("First launch and subsequent launch") {
        REQUIRE(Daw::migrateSettings(appData).wasOk());
        CHECK_FALSE(legacy.exists());
        CHECK(target.getChildFile("recent.theme").loadFileAsString() == "Fold");
        REQUIRE(Daw::migrateSettings(appData).wasOk());
    }

    SECTION("Existing Strata settings take priority") {
        REQUIRE(target.createDirectory().wasOk());
        REQUIRE(target.getChildFile("recent.theme").replaceWithText("Mesa"));
        REQUIRE(Daw::migrateSettings(appData).wasOk());
        CHECK(target.getChildFile("recent.theme").loadFileAsString() == "Mesa");
        CHECK(legacy.getChildFile("recent.theme").loadFileAsString() == "Fold");
    }

    CHECK(target.getChildFile("plugins.xml").loadFileAsString() == "catalog");
    CHECK_FALSE(legacy.getChildFile("plugins.xml").exists());
    REQUIRE(appData.deleteRecursively());
}
