#include "PresetBrowserPresentation.h"

namespace PresetBrowserPresentation {
namespace {

void placeWaveControls(Frame& frame, juce::Rectangle<int>& bounds, int width) {
    frame.waveControls = bounds.removeFromTop(32);
    auto row = frame.waveControls.withPosition(0, 0).reduced(3, 4);
    frame.waveFolder = row.removeFromRight(24);
    row.removeFromRight(3);
    frame.waveUp = row.removeFromRight(30);
    row.removeFromRight(10);
    frame.subfolder = row.removeFromRight(juce::jmin(220, int(width * 0.2)));
    row.removeFromLeft(1);
    frame.subfolderLabel = row.removeFromRight(85);
    frame.directoryLabel = row.removeFromLeft(40);
    row.removeFromLeft(5);
    frame.directory = row;
}

}

const std::array<Column, 12>& columns() {
    static const std::array<Column, 12> result {{
        { "Preset Name", DocumentDetails::Name,       230, 100, 300 },
        { "Author",      DocumentDetails::Author,     210, 100, 300 },
        { "Pack",        DocumentDetails::Pack,       100,  80, 250 },
        { "Revision",    DocumentDetails::Revision,    90,  45, 100, false },
        { "Date",        DocumentDetails::Date,       140,  80, 135 },
        { "Modified",    DocumentDetails::Modified,   140,  80, 135, false },
        { "Tag",         DocumentDetails::Tag,        100,  80, 200 },
        { "Ver.",        DocumentDetails::Version,     40,  35,  50, false },
        { "Size",        DocumentDetails::Size,        80,  60, 100, false },
        { "Rating",      DocumentDetails::Rating,     125, 100, 200 },
        { "Shr",         DocumentDetails::UploadCol,   30,  30,  30, true, false, false },
        { "Rmv",         DocumentDetails::DismissCol,  30,  30,  30, true, false, false }
    }};
    return result;
}

std::vector<ColumnPlacement> localColumns(int availableWidth) {
    juce::StretchableObjectResizer resizer;
    std::vector<ColumnPlacement> result;
    for (const auto& column : columns()) {
        if (column.visible && column.localBrowser) {
            resizer.addItem(column.width, column.minimumWidth, column.maximumWidth);
            result.push_back({ column.title, column.id, 0, column.width, column.minimumWidth, column.maximumWidth });
        }
    }
    resizer.resizeToFit(juce::jmax(0, availableWidth));

    int x = 0;
    for (std::size_t index = 0; index < result.size(); ++index) {
        auto& column = result[index];
        column.x = x;
        column.width = juce::jlimit(column.minimumWidth, column.maximumWidth, int(resizer.getItemSize(int(index))));
        x += column.width;
    }
    return result;
}

Frame frame(int width, int height, int navigationWidth, int viewWidth, bool wave) {
    Frame result;
    result.background = juce::Colour::greyLevel(0.14f);
    result.captionInk = juce::Colour::greyLevel(0.65f);
    result.captionShadow = juce::Colour::greyLevel(0.04f);
    auto bounds = juce::Rectangle<int>(0, 0, width, height).reduced(4, 8);
    auto top = bounds.removeFromTop(40).reduced(0, 5);
    top.removeFromLeft(15);
    result.navigation = top.removeFromLeft(navigationWidth).translated(0, 3);
    top.removeFromLeft(15);
    result.view = top.removeFromLeft(viewWidth).translated(0, 3);

    constexpr float tagPortion = 0.3f;
    constexpr float searchPortion = 0.35f;
    constexpr float spacePortion = 0.5f - searchPortion * 0.5f - tagPortion;
    result.tags = top.removeFromRight(int(float(width) * tagPortion));
    top.removeFromRight(int(float(width) * spacePortion));
    result.search = top.removeFromRight(int(float(width) * searchPortion));

    if (navigationWidth > 0) {
        result.captions.push_back({ "NAV", result.navigation.withWidth(48), result.navigation.getY() - 5 });
    }
    if (viewWidth > 0) {
        result.captions.push_back({ "VIEW", result.view.withWidth(72), result.view.getY() - 5 });
    }
    result.captions.push_back({ "TAGS", result.tags, result.tags.getY() - 5 });
    if (wave) {
        placeWaveControls(result, bounds, width);
    }
    result.table = bounds;
    return result;
}

}
