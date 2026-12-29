#include "UI/PresetBrowserComponents.h"

#include <algorithm>

#include "UI/CanvasChromePalette.h"
#include "UI/SidebarMediaRow.h"

namespace CycleV2 {

namespace {

constexpr int minimumWidth = 162;
constexpr int cardHeight = 106;
constexpr int cardGap = 9;
constexpr int cardInset = 6;

void drawStars(juce::Graphics& graphics, int rating, juce::Rectangle<float> bounds) {
    for (int star = 0; star < 5; ++star) {
        graphics.setColour(star < rating
                ? CanvasChromePalette::navigationAccent
                : CanvasChromePalette::mutedText.withAlpha(0.34f));
        const auto mark = bounds.removeFromLeft(14.f)
                .withSizeKeepingCentre(9.f, 9.f);
        juce::Path shape;
        shape.addStar(
                mark.getCentre(),
                5,
                2.1f,
                4.4f,
                -juce::MathConstants<float>::halfPi);
        if (star < rating) {
            graphics.fillPath(shape);
        } else {
            graphics.strokePath(shape, juce::PathStrokeType(0.85f));
        }
    }
}

}

namespace PresetBrowserPainting {

static void drawPreviewPlaceholder(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds) {
    graphics.setColour(CanvasChromePalette::insetBackground);
    graphics.fillRect(bounds);
    graphics.setColour(CanvasChromePalette::gridMinor.withAlpha(0.7f));
    for (int column = 1; column < 8; ++column) {
        const float x = bounds.getX() + bounds.getWidth() * (float) column / 8.f;
        graphics.drawVerticalLine(juce::roundToInt(x), bounds.getY(), bounds.getBottom());
    }
    for (int row = 1; row < 4; ++row) {
        const float y = bounds.getY() + bounds.getHeight() * (float) row / 4.f;
        graphics.drawHorizontalLine(juce::roundToInt(y), bounds.getX(), bounds.getRight());
    }
    graphics.setColour(CanvasChromePalette::navigationAccent.withAlpha(0.28f));
    const float quarterWidth = bounds.getWidth() * 0.25f;
    const float amplitude = bounds.getHeight() * 0.17f;
    juce::Path wave;
    wave.startNewSubPath(bounds.getX(), bounds.getCentreY());
    wave.cubicTo(
            bounds.getX() + quarterWidth * 0.5f, bounds.getCentreY() - amplitude,
            bounds.getX() + quarterWidth * 0.5f, bounds.getCentreY() - amplitude,
            bounds.getX() + quarterWidth, bounds.getCentreY());
    wave.cubicTo(
            bounds.getX() + quarterWidth * 1.5f, bounds.getCentreY() + amplitude,
            bounds.getX() + quarterWidth * 1.5f, bounds.getCentreY() + amplitude,
            bounds.getX() + quarterWidth * 2.f, bounds.getCentreY());
    wave.cubicTo(
            bounds.getX() + quarterWidth * 2.5f, bounds.getCentreY() - amplitude,
            bounds.getX() + quarterWidth * 2.5f, bounds.getCentreY() - amplitude,
            bounds.getX() + quarterWidth * 3.f, bounds.getCentreY());
    wave.cubicTo(
            bounds.getX() + quarterWidth * 3.5f, bounds.getCentreY() + amplitude,
            bounds.getX() + quarterWidth * 3.5f, bounds.getCentreY() + amplitude,
            bounds.getRight(), bounds.getCentreY());
    graphics.strokePath(wave, juce::PathStrokeType(1.2f));
}

void drawPreview(
        juce::Graphics& graphics,
        const PresetLibraryRecord& record,
        PresetThumbnailCache& thumbnails,
        juce::Rectangle<float> bounds,
        bool drawBorder) {
    const juce::Image preview = thumbnails.imageFor(record);
    if (preview.isValid()) {
        graphics.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
        graphics.drawImage(preview, bounds);
    } else {
        drawPreviewPlaceholder(graphics, bounds);
    }
    if (drawBorder) {
        graphics.setColour(CanvasChromePalette::border.withAlpha(0.8f));
        graphics.drawRect(bounds, 1.f);
    }
}

}

void PresetCardGrid::setResults(
        const std::vector<PresetLibraryRecord>& records,
        const std::vector<int>& visibleIndices) {
    juce::File selectedFile;
    if (const auto* current = selectedRecord()) {
        selectedFile = current->file;
    }
    library = records;
    indices = visibleIndices;
    selected = indices.empty() ? -1 : 0;
    hovered = -1;
    if (selectedFile != juce::File()) {
        for (int index = 0; index < (int) indices.size(); ++index) {
            if (library[(size_t) indices[(size_t) index]].file == selectedFile) {
                selected = index;
                break;
            }
        }
    }
    repaint();
}

void PresetCardGrid::setCallbacks(
        SelectionCallback selectionCallback,
        OpenCallback openCallback) {
    onSelection = std::move(selectionCallback);
    onOpen = std::move(openCallback);
}

void PresetCardGrid::setFavoriteCallback(
        std::function<void(const juce::File&)> callback) {
    onFavorite = std::move(callback);
}

void PresetCardGrid::moveSelection(int columnDelta, int rowDelta) {
    if (indices.empty()) {
        return;
    }
    const int columns = columnCount(getWidth());
    select(juce::jlimit(0, (int) indices.size() - 1,
            selected + columnDelta + rowDelta * columns));
}

const PresetLibraryRecord* PresetCardGrid::selectedRecord() const {
    if (selected < 0 || selected >= (int) indices.size()) {
        return nullptr;
    }
    const int recordIndex = indices[(size_t) selected];
    if (recordIndex < 0 || recordIndex >= (int) library.size()) {
        return nullptr;
    }
    return &library[(size_t) recordIndex];
}

int PresetCardGrid::contentHeightForWidth(int width) const {
    const int columns = columnCount(width);
    const int rows = ((int) indices.size() + columns - 1) / columns;
    return juce::jmax(1, rows) * (cardHeight + cardGap) + cardGap;
}

void PresetCardGrid::paint(juce::Graphics& graphics) {
    const auto clip = graphics.getClipBounds();
    for (int visibleIndex = 0; visibleIndex < (int) indices.size(); ++visibleIndex) {
        const int recordIndex = indices[(size_t) visibleIndex];
        const auto& record = library[(size_t) recordIndex];
        const auto card = cardBounds(visibleIndex).toFloat();
        if (!clip.intersects(card.toNearestInt())) {
            continue;
        }
        const bool isSelected = visibleIndex == selected;
        const bool isHovered = visibleIndex == hovered;

        graphics.setColour(isSelected
                ? CanvasChromePalette::raisedSurface
                : isHovered
                        ? CanvasChromePalette::hoveredControlSurface
                        : CanvasChromePalette::surface);
        graphics.fillRoundedRectangle(card, 5.f);
        graphics.setColour(isSelected
                ? CanvasChromePalette::navigationAccent
                : CanvasChromePalette::border.withAlpha(0.76f));
        graphics.drawRoundedRectangle(card.reduced(1.f), 5.f, isSelected ? 2.f : 1.f);

        auto inner = card.reduced((float) cardInset);
        auto previewBounds = inner.removeFromTop(inner.getHeight() - 24.f);
        PresetBrowserPainting::drawPreview(
                graphics, record, thumbnails, previewBounds);

        inner.removeFromTop(4.f);
        auto nameRow = inner.removeFromTop(20.f);
        const auto starBounds = favoriteBounds(visibleIndex);
        SidebarMediaRow::paintStar(graphics, starBounds,
                favorites != nullptr && favorites->isPresetFavorite(record.file));
        nameRow.removeFromLeft(23.f);
        graphics.setColour(CanvasChromePalette::text);
        graphics.setFont(juce::FontOptions(13.f).withStyle("Bold"));
        graphics.drawFittedText(record.name, nameRow.toNearestInt(),
                juce::Justification::centredLeft, 1);
    }
}

void PresetCardGrid::mouseDown(const juce::MouseEvent& event) {
    const int hit = indexAt(event.getPosition());
    if (hit >= 0 && favoriteBounds(hit).contains(event.position) && onFavorite) {
        onFavorite(library[(size_t) indices[(size_t) hit]].file);
        return;
    }
    select(hit);
}

void PresetCardGrid::mouseDoubleClick(const juce::MouseEvent& event) {
    const int hit = indexAt(event.getPosition());
    if (hit < 0) {
        return;
    }
    if (favoriteBounds(hit).contains(event.position)) {
        return;
    }
    select(hit);
    if (onOpen) {
        onOpen();
    }
}

void PresetCardGrid::mouseMove(const juce::MouseEvent& event) {
    const int nextHovered = indexAt(event.getPosition());
    if (nextHovered != hovered) {
        hovered = nextHovered;
        repaint();
    }
}

void PresetCardGrid::mouseExit(const juce::MouseEvent&) {
    if (hovered >= 0) {
        hovered = -1;
        repaint();
    }
}

int PresetCardGrid::columnCount(int width) const {
    return juce::jmax(1, (width - cardGap) / (minimumWidth + cardGap));
}

int PresetCardGrid::indexAt(juce::Point<int> position) const {
    for (int index = 0; index < (int) indices.size(); ++index) {
        if (cardBounds(index).contains(position)) {
            return index;
        }
    }
    return -1;
}

juce::Rectangle<int> PresetCardGrid::cardBounds(int visibleIndex) const {
    const int columns = columnCount(getWidth());
    const int cardWidth = (getWidth() - cardGap) / columns - cardGap;
    const int column = visibleIndex % columns;
    const int row = visibleIndex / columns;
    return {
            cardGap + column * (cardWidth + cardGap),
            cardGap + row * (cardHeight + cardGap),
            cardWidth,
            cardHeight
    };
}

juce::Rectangle<float> PresetCardGrid::favoriteBounds(int visibleIndex) const {
    const auto card = cardBounds(visibleIndex).toFloat();
    return { card.getX() + (float) cardInset,
            card.getBottom() - cardInset - 20.f, 20.f, 20.f };
}

void PresetCardGrid::select(int visibleIndex) {
    if (visibleIndex < 0 || visibleIndex >= (int) indices.size() || visibleIndex == selected) {
        return;
    }
    selected = visibleIndex;
    repaint();
    if (onSelection) {
        onSelection();
    }
}

void PresetDetailPanel::setRecord(const PresetLibraryRecord* recordToUse) {
    hasRecord = recordToUse != nullptr;
    record = hasRecord ? *recordToUse : PresetLibraryRecord {};
    repaint();
}

void PresetDetailPanel::paint(juce::Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::surface);
    graphics.setColour(CanvasChromePalette::border.withAlpha(0.8f));
    graphics.drawLine(0.f, 0.f, 0.f, (float) getHeight());
    if (!hasRecord) {
        graphics.setColour(CanvasChromePalette::mutedText);
        graphics.drawText("No matching presets", getLocalBounds(), juce::Justification::centred);
        return;
    }

    auto bounds = getLocalBounds().reduced(20);
    bounds.removeFromBottom(58);
    auto previewBounds = bounds.removeFromTop(132).toFloat();
    PresetBrowserPainting::drawPreview(
            graphics, record, thumbnails, previewBounds);
    bounds.removeFromTop(19);

    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(juce::FontOptions(19.f).withStyle("Bold"));
    graphics.drawFittedText(record.name, bounds.removeFromTop(27),
            juce::Justification::centredLeft, 1);
    if (record.presentation.rating > 0) {
        drawStars(graphics, record.presentation.rating, bounds.removeFromTop(20).toFloat());
    }
    bounds.removeFromTop(13);

    auto drawField = [&](const juce::String& label, const juce::String& value) {
        graphics.setFont(juce::FontOptions(10.f).withStyle("Bold"));
        graphics.setColour(CanvasChromePalette::mutedText);
        graphics.drawText(label, bounds.removeFromTop(17), juce::Justification::centredLeft);
        graphics.setFont(juce::FontOptions(12.f));
        graphics.setColour(CanvasChromePalette::text.withAlpha(0.9f));
        graphics.drawText(value, bounds.removeFromTop(22), juce::Justification::centredLeft);
        bounds.removeFromTop(8);
    };
    if (record.presentation.author.isNotEmpty()) {
        drawField("AUTHOR", record.presentation.author);
    }
    drawField("PACK", record.presentation.pack);

    if (record.presentation.tags.size() > 0) {
        graphics.setColour(CanvasChromePalette::navigationAccent.withAlpha(0.15f));
        auto tagBounds = bounds.removeFromTop(25);
        graphics.fillRoundedRectangle(tagBounds.toFloat(), 4.f);
        graphics.setColour(CanvasChromePalette::navigationAccent);
        graphics.setFont(juce::FontOptions(10.f).withStyle("Bold"));
        graphics.drawFittedText(record.presentation.tags.joinIntoString("  ").toUpperCase(),
                tagBounds.reduced(8, 0), juce::Justification::centredLeft, 1);
    }
    bounds.removeFromTop(16);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.setFont(juce::FontOptions(11.f));
    graphics.drawFittedText(record.presentation.description, bounds,
            juce::Justification::topLeft, 8);
}

}
