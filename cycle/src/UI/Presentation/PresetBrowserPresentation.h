#pragma once

#include <array>
#include <optional>
#include <vector>

#include <App/Doc/DocumentDetails.h>
#include <UI/Presentation/TableHeaderPresentation.h>

namespace PresetBrowserPresentation {

inline constexpr int preferredWidth = 800;
inline constexpr int preferredHeight = 600;
inline constexpr int rowHeight = 21;
inline constexpr int headerHeight = 28;
inline constexpr int autoSizeWidth = 150;

struct Column {
    const char* title;
    int id {};
    int width {};
    int minimumWidth {};
    int maximumWidth {};
    bool visible { true };
    bool resizableAndSortable { true };
    bool localBrowser { true };
};

struct ColumnPlacement {
    juce::String title;
    int id {};
    int x {};
    int width {};
    int minimumWidth {};
    int maximumWidth {};
};

struct Caption {
    juce::String text;
    juce::Rectangle<int> area;
    int baseline {};
};

struct Frame {
    juce::Colour background;
    juce::Rectangle<int> navigation;
    juce::Rectangle<int> view;
    juce::Rectangle<int> search;
    juce::Rectangle<int> tags;
    juce::Rectangle<int> table;
    juce::Rectangle<int> waveControls;
    juce::Rectangle<int> waveFolder;
    juce::Rectangle<int> waveUp;
    juce::Rectangle<int> subfolder;
    juce::Rectangle<int> subfolderLabel;
    juce::Rectangle<int> directoryLabel;
    juce::Rectangle<int> directory;
    std::vector<Caption> captions;
    float captionFontHeight { 7.4f };
    juce::Colour captionInk;
    juce::Colour captionShadow;
};

struct RowBackground {
    std::array<juce::Colour, 3> stops;
    int height {};
};

enum class TextAlignment { Baseline, Left, Right };

struct Text {
    juce::String text;
    juce::Rectangle<int> bounds;
    juce::Point<int> baseline;
    juce::Colour ink;
    juce::Colour shadowInk { juce::Colour::greyLevel(0.04f) };
    float fontHeight {};
    TextAlignment alignment { TextAlignment::Baseline };
    bool shadow {};
};

struct Rating {
    int width {};
    int filledWidth {};
    int lineCount {};
    juce::Colour background;
    juce::Colour foreground;
};

struct Cell {
    juce::Rectangle<int> bounds;
    juce::Rectangle<int> divider;
    juce::Colour dividerInk;
    std::vector<Text> texts;
    std::optional<Rating> rating;
};

struct Row {
    RowBackground background;
    std::vector<Cell> cells;
};

struct HeaderColumn {
    juce::Rectangle<int> bounds;
    TableHeaderPresentation::Column paint;
};

struct Header {
    juce::Colour background;
    std::vector<HeaderColumn> columns;
};

const std::array<Column, 12>& columns();
// Uses JUCE's original stretch-to-fit allocator; local defaults exclude network actions.
std::vector<ColumnPlacement> localColumns(int availableWidth);
Frame frame(int width, int height, int navigationWidth = 51, int viewWidth = 0, bool wave = false);
RowBackground rowBackground(int rowIndex, int height, bool selected, const DocumentDetails& details,
                            bool newlyDownloaded, juce::int64 nowMillis);
Cell cell(const DocumentDetails& details, int columnId, int width, int height, bool includeRating = false);
Rating rating(int width, int height, float value);
Row row(const DocumentDetails& details, const std::vector<ColumnPlacement>& columns,
        int height, int rowIndex, bool selected, juce::int64 nowMillis);
Header header(const std::vector<ColumnPlacement>& columns, int height,
              int sortColumn, bool ascending, int hoveredColumn, int pressedColumn);

}
