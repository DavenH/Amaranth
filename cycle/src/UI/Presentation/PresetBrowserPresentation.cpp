#include <utility>

#include "PresetBrowserPresentation.h"

namespace PresetBrowserPresentation {
namespace {

Text shadowed(const juce::String& text, int baseline, float height) {
    Text result;
    result.text = text;
    result.baseline = { 5, baseline };
    result.ink = juce::Colour::greyLevel(0.65f);
    result.fontHeight = height;
    result.shadow = true;
    return result;
}

Text aligned(const juce::String& text, juce::Rectangle<int> bounds, float height,
             TextAlignment alignment, float brightness = 0.64f) {
    Text result;
    result.text = text;
    result.bounds = bounds;
    result.ink = juce::Colour::greyLevel(brightness);
    result.fontHeight = height;
    result.alignment = alignment;
    return result;
}

void sizeText(Cell& cell, int sizeBytes, int width, int height) {
    float bytes = float(sizeBytes) / 1024.f;
    juce::String unit = "KB";
    int precision = bytes > 10.f ? 1 : 2;
    if (bytes > 1024.f) {
        bytes /= 1024.f;
        unit = "MB";
        precision = 2;
    }
    cell.texts.push_back(aligned(juce::String(bytes, precision), { 5, 0, width - 35, height }, 12,
                                 TextAlignment::Right));
    cell.texts.push_back(aligned(unit, { 5, 0, width - 15, height }, 12, TextAlignment::Right, 0.6f));
}

}

RowBackground rowBackground(int rowIndex, int height, bool selected, const DocumentDetails& details,
                            bool newlyDownloaded, juce::int64 nowMillis) {
    const bool odd = (rowIndex & 1) != 0;
    const float middleDiff = selected ? -0.02f : odd ? 0.01f : -0.01f;
    const float brightness = selected ? 0.4f : odd ? 0.18f : 0.16f;
    const float hue = newlyDownloaded ? 0.f : 0.6f;
    float saturation = newlyDownloaded ? 0.6f : details.isRemote() ? 0.3f : details.isWave() ? 0.2f : 0.f;
    if (nowMillis - details.getDateMillis() < 2 * juce::int64(86400) * 1000) {
        saturation += 0.2f;
    }
    const auto edge = juce::Colour::fromHSV(hue, saturation, brightness, 1.f);
    const auto middle = juce::Colour::fromHSV(hue, saturation, brightness + middleDiff, 1.f);
    return { { edge, middle, edge }, height };
}

Cell cell(const DocumentDetails& details, int columnId, int width, int height, bool includeRating) {
    Cell result;
    result.bounds = { 0, 0, width, height };
    result.divider = { width - 1, 0, 1, height };
    result.dividerInk = juce::Colours::black.withAlpha(0.25f);
    switch (columnId) {
        case DocumentDetails::Name:
            result.texts.push_back(shadowed(details.getName(), 15, 14));
            break;
        case DocumentDetails::Author:
            if (!details.isWave()) {
                result.texts.push_back(shadowed(details.getAuthor(), 15, 14));
            }
            break;
        case DocumentDetails::Pack:
            result.texts.push_back(shadowed(details.getPack(), 15, 14));
            break;
        case DocumentDetails::Tag:
            result.texts.push_back(shadowed(details.getTags().isEmpty() ? juce::String() : details.getTags()[0], 15, 14));
            break;
        case DocumentDetails::Size:
            sizeText(result, details.getSizeBytes(), width, height);
            break;
        case DocumentDetails::Revision:
            if (details.getRevision() >= 0) {
                result.texts.push_back(aligned(juce::String(details.getRevision()), { 10, 0, width, height }, 12,
                                               TextAlignment::Left));
            }
            break;
        case DocumentDetails::Date:
        case DocumentDetails::Modified: {
            const juce::Time time(columnId == DocumentDetails::Date ? details.getDateMillis() : details.getModifMillis());
            result.texts.push_back(shadowed(time.formatted(L"%d \u00b7 %m \u00b7 %y"), 13, 10));
            break;
        }
        case DocumentDetails::Version:
            result.texts.push_back(aligned(juce::String(details.getProductVersion(), 1), { 5, 0, width, height }, 12,
                                           TextAlignment::Left));
            break;
        case DocumentDetails::Rating:
            if (includeRating && !details.isWave()) {
                result.rating = rating(width, height, details.getRating());
            }
            break;
        default:
            break;
    }
    return result;
}

Rating rating(int width, int height, float value) {
    const int end = width > 0 ? juce::jlimit(0, width - 1, int(width * (value / 10.0))) : 0;
    return { width, juce::jmax(0, end - 1), juce::jmax(0, (height - 2) / 2),
             juce::Colours::black.withAlpha(0.4f), juce::Colour(255, 190, 0).withAlpha(0.3f) };
}

Row row(const DocumentDetails& details, const std::vector<ColumnPlacement>& columns,
        int height, int rowIndex, bool selected, juce::int64 nowMillis) {
    Row result;
    result.background = rowBackground(rowIndex, height, selected, details, details.isNew(), nowMillis);
    result.cells.reserve(columns.size());
    for (const auto& column : columns) {
        auto prepared = cell(details, column.id, column.width, height, true);
        prepared.bounds.setX(column.x);
        result.cells.push_back(std::move(prepared));
    }
    return result;
}

Header header(const std::vector<ColumnPlacement>& columns, int height,
              int sortColumn, bool ascending, int hoveredColumn, int pressedColumn) {
    Header result;
    result.background = TableHeaderPresentation::background();
    result.columns.reserve(columns.size());
    for (const auto& column : columns) {
        result.columns.push_back({ { column.x, 0, column.width, height },
            TableHeaderPresentation::column(column.title, column.width, height, column.id == hoveredColumn,
                                             column.id == pressedColumn, column.id == sortColumn, ascending) });
    }
    return result;
}

}
