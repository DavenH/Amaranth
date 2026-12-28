#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "../../UI/Presentation/PresetBrowserPresentation.h"

namespace {

namespace Browser = PresetBrowserPresentation;
using Rect = juce::Rectangle<int>;
constexpr juce::int64 day = 86400000;
constexpr juce::int64 now = 1700000000000;

// Frozen PresetPage::resized, independent of the extracted layout.
std::array<Rect, 5> originalFrame(int width, int height, bool wave) {
    auto bounds = Rect(0, 0, width, height).reduced(4, 8);
    auto top = bounds.removeFromTop(40).reduced(0, 5);
    top.removeFromLeft(15);
    const auto navigation = top.removeFromLeft(51).translated(0, 3);
    top.removeFromLeft(15);
    const auto view = top.removeFromLeft(76).translated(0, 3);
    const float tagPortion = 0.3f;
    const float searchPortion = 0.35f;
    const float spacePortion = 0.5f - searchPortion * 0.5f - tagPortion;
    const auto tags = top.removeFromRight(int(float(width) * tagPortion));
    top.removeFromRight(int(float(width) * spacePortion));
    const auto search = top.removeFromRight(int(float(width) * searchPortion));
    if (wave) {
        bounds.removeFromTop(32);
    }
    return { navigation, view, tags, search, bounds };
}

std::array<juce::Colour, 3> originalRow(int index, bool selected, bool recent, bool downloaded, bool remote, bool wave) {
    const bool odd = (index & 1) != 0;
    const float brightness = selected ? 0.4f : odd ? 0.18f : 0.16f;
    const float middle = selected ? -0.02f : odd ? 0.01f : -0.01f;
    const float hue = downloaded ? 0.f : 0.6f;
    const float saturation = (downloaded ? 0.6f : remote ? 0.3f : wave ? 0.2f : 0.f) + (recent ? 0.2f : 0.f);
    const auto edge = juce::Colour::fromHSV(hue, saturation, brightness, 1);
    return { edge, juce::Colour::fromHSV(hue, saturation, brightness + middle, 1), edge };
}

}

TEST_CASE("Preset Browser preserves the original modal frame and legacy wave-control layout",
          "[cycle][preset-browser][presentation][geometry]") {
    REQUIRE(Browser::preferredWidth == 800);
    REQUIRE(Browser::preferredHeight == 600);
    REQUIRE(Browser::rowHeight == 21);
    REQUIRE(Browser::headerHeight == 28);
    for (int width : { 640, 800, 1001 }) {
        for (int height : { 400, 600, 731 }) {
            for (bool wave : { false, true }) {
                const auto actual = Browser::frame(width, height, 51, 76, wave);
                const auto expected = originalFrame(width, height, wave);
                const std::array<Rect, 5> placements { actual.navigation, actual.view, actual.tags, actual.search, actual.table };
                REQUIRE(placements == expected);
                REQUIRE(actual.table.getX() == width - actual.table.getRight());
                REQUIRE(actual.table.getBottom() == height - 8);
                REQUIRE(actual.background == juce::Colour::greyLevel(0.14f));
                if (wave) {
                    REQUIRE(actual.waveControls == Rect(4, 48, width - 8, 32));
                    REQUIRE(actual.waveFolder.getRight() == width - 11);
                    REQUIRE(actual.waveFolder.getY() == 4);
                    REQUIRE(actual.directoryLabel.getX() == 4);
                    REQUIRE(actual.directoryLabel.getHeight() == 24);
                }
            }
        }
    }
    const auto local = Browser::frame(800, 600);
    REQUIRE(local.table == Rect(4, 48, 792, 544));
    REQUIRE(local.navigation == Rect(19, 16, 51, 30));
    REQUIRE(local.tags == Rect(556, 13, 240, 30));
    REQUIRE(local.search == Rect(257, 13, 280, 30));
    REQUIRE(local.view.isEmpty());
    REQUIRE(local.captions.size() == 2);
    REQUIRE(local.captions[0].text == "NAV");
    REQUIRE(local.captions[1].text == "TAGS");
}

TEST_CASE("Preset Browser local columns retain original IDs constraints and JUCE stretch allocation",
          "[cycle][preset-browser][presentation][columns]") {
    const std::array<int, 6> ids { 1, 2, 3, 5, 10, 7 };
    const std::array<int, 6> widths { 230, 210, 100, 140, 100, 125 };
    const std::array<int, 6> minimums { 100, 100, 80, 80, 80, 100 };
    const std::array<int, 6> maximums { 300, 300, 250, 135, 200, 200 };
    REQUIRE(Browser::columns().size() == 12);
    for (int available : { 360, 772, 792, 1000, 3000 }) {
        juce::StretchableObjectResizer original;
        for (std::size_t index = 0; index < ids.size(); ++index) {
            original.addItem(widths[index], minimums[index], maximums[index]);
        }
        original.resizeToFit(available);
        const auto actual = Browser::localColumns(available);
        REQUIRE(actual.size() == ids.size());
        int x = 0;
        for (std::size_t index = 0; index < ids.size(); ++index) {
            REQUIRE(actual[index].id == ids[index]);
            REQUIRE(actual[index].x == x);
            REQUIRE(actual[index].minimumWidth == minimums[index]);
            REQUIRE(actual[index].maximumWidth == maximums[index]);
            REQUIRE(actual[index].width == juce::jlimit(minimums[index], maximums[index], int(original.getItemSize(int(index)))));
            x += actual[index].width;
        }
    }
}

TEST_CASE("Preset Browser row colors preserve selection alternation recency and legacy source tints",
          "[cycle][preset-browser][presentation][rows]") {
    for (int index : { 0, 1, 28, 29 }) {
        for (bool selected : { false, true }) {
            for (bool downloaded : { false, true }) {
                for (bool remote : { false, true }) {
                    for (bool wave : { false, true }) {
                        for (juce::int64 age : { day, 2 * day - 1, 2 * day, 3 * day }) {
                            DocumentDetails details;
                            details.setDateMillis(now - age);
                            details.setIsRemote(remote);
                            details.setIsWave(wave);
                            const auto actual = Browser::rowBackground(index, 21, selected, details, downloaded, now);
                            REQUIRE(actual.stops == originalRow(index, selected, age < 2 * day, downloaded, remote, wave));
                            REQUIRE(actual.height == 21);
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("Preset Browser header facts preserve original text baselines and state precedence",
          "[cycle][preset-browser][presentation][header]") {
    const auto columns = Browser::localColumns(792);
    const auto header = Browser::header(columns, 28, DocumentDetails::Name, true,
                                        DocumentDetails::Name, DocumentDetails::Name);
    REQUIRE(header.background == juce::Colour::greyLevel(0.08f));
    REQUIRE(header.columns[0].paint.background == juce::Colour::fromHSV(0.6f, 0.4f, 0.3f, 1));
    REQUIRE(header.columns[0].paint.title == "Preset Name");
    REQUIRE(header.columns[0].paint.baseline == juce::Point<int>(4, 19));
    REQUIRE(header.columns[0].paint.fontHeight == 15);
    REQUIRE(header.columns[0].paint.sorted);
    REQUIRE_FALSE(header.columns[1].paint.sorted);
    REQUIRE(header.columns[0].paint.fill.getHeight() == 27);
}

TEST_CASE("Preset Browser cells own original metadata formatting and rating stripe facts",
          "[cycle][preset-browser][presentation][metadata]") {
    DocumentDetails details;
    details.setName("Epiano2");
    details.setAuthor("Daven");
    details.setPack("Factory");
    details.setTags(juce::StringArray { "Keys", "Electric" });
    details.setRevision(3);
    details.setProductVersion(1.2);
    details.setDateMillis(now - 3 * day);
    details.setModifiedMillis(now);
    details.setRating(6.5);
    auto prepared = Browser::row(details, Browser::localColumns(792), 21, 0, true, now);
    details.setName("Changed after publication");
    REQUIRE(prepared.cells[0].texts[0].text == "Epiano2");
    REQUIRE(prepared.cells[0].texts[0].baseline == juce::Point<int>(5, 15));
    REQUIRE(prepared.cells[0].texts[0].fontHeight == 14);
    REQUIRE(prepared.cells[3].texts[0].text == juce::Time(now - 3 * day).formatted(L"%d \u00b7 %m \u00b7 %y"));
    REQUIRE(prepared.cells[3].texts[0].baseline == juce::Point<int>(5, 13));
    REQUIRE(prepared.cells[3].texts[0].fontHeight == 10);
    REQUIRE(prepared.cells[4].texts[0].text == "Keys");
    REQUIRE(prepared.cells[5].rating.has_value());
    REQUIRE(Browser::cell(details, DocumentDetails::Rating, 125, 21).texts.empty());
    REQUIRE_FALSE(Browser::cell(details, DocumentDetails::Rating, 125, 21).rating.has_value());

    for (int bytes : { 1024, 10240, 11264, 1048576, 2097152 }) {
        details.setSizeBytes(bytes);
        const auto cell = Browser::cell(details, DocumentDetails::Size, 80, 21);
        REQUIRE(cell.texts.size() == 2);
        const bool megabytes = bytes > 1048576;
        REQUIRE(cell.texts[0].text == juce::String(bytes / (megabytes ? 1048576.f : 1024.f),
                                                 megabytes || bytes <= 10240 ? 2 : 1));
        REQUIRE(cell.texts[1].text == (megabytes ? "MB" : "KB"));
        REQUIRE(cell.divider == Rect(79, 0, 1, 21));
    }
    details.setIsWave(true);
    REQUIRE(Browser::cell(details, DocumentDetails::Author, 210, 21).texts.empty());
    REQUIRE_FALSE(Browser::cell(details, DocumentDetails::Rating, 125, 21, true).rating.has_value());
    details.setRevision(-1);
    REQUIRE(Browser::cell(details, DocumentDetails::Revision, 90, 21).texts.empty());
    const auto rating = Browser::rating(125, 21, 6.5f);
    REQUIRE(rating.lineCount == 9);
    REQUIRE(rating.filledWidth == 80);
    REQUIRE(Browser::rating(125, 21, 0).filledWidth == 0);
    REQUIRE(Browser::rating(125, 21, 10).filledWidth == 123);
}
