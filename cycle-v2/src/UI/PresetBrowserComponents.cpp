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

}

namespace PresetBrowserPainting {

void drawFolder(juce::Graphics& graphics, juce::Rectangle<float> area) {
    juce::Path folder;
    folder.startNewSubPath(0.f, 1.f);
    folder.lineTo(5.f, 1.f);
    folder.lineTo(7.f, 3.f);
    folder.lineTo(14.f, 3.f);
    folder.lineTo(14.f, 12.f);
    folder.lineTo(0.f, 12.f);
    folder.closeSubPath();
    folder.scaleToFit(area.getCentreX() - 7.f, area.getCentreY() - 5.5f, 14.f, 11.f, true);
    graphics.strokePath(folder.createPathWithRoundedCorners(1.5f), juce::PathStrokeType(1.15f));
}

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

juce::String PresetCardGrid::getTooltip() {
    if (!juce::isPositiveAndBelow(hovered, (int) indices.size())) {
        return {};
    }
    const auto& record = library[(size_t) indices[(size_t) hovered]];
    const auto& info = record.presentation;
    juce::StringArray details { record.name, info.author, info.pack, info.tags.joinIntoString(", ") };
    if (info.rating > 0) {
        details.add(juce::String(info.rating) + " out of 5");
    }
    details.add(info.description);
    details.removeEmptyStrings();
    return details.joinIntoString("\n");
}

void PresetCardGrid::paint(juce::Graphics& graphics) {
    if (indices.empty()) {
        graphics.setColour(CanvasChromePalette::mutedText);
        graphics.drawText("No matching presets", getLocalBounds(), juce::Justification::centred);
        return;
    }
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
                ? CanvasChromePalette::focus
                : CanvasChromePalette::border.withAlpha(0.76f));
        const float stroke = isSelected ? 2.f : 1.f;
        graphics.drawRoundedRectangle(card.reduced(stroke * 0.5f), 5.f, stroke);

        auto inner = card.reduced((float) cardInset);
        auto previewBounds = inner.removeFromTop(inner.getHeight() - 24.f);
        PresetBrowserPainting::drawPreview(
                graphics, record, thumbnails, previewBounds);

        inner.removeFromTop(4.f);
        auto nameRow = inner.removeFromTop(20.f);
        if (favorites != nullptr) {
            SidebarMediaRow::paintStar(graphics, favoriteBounds(visibleIndex),
                    favorites->isPresetFavorite(record.file));
            nameRow.removeFromLeft(23.f);
        }
        if ((isSelected || isHovered) && record.metadataReady && onChoosePack) {
            const auto button = packBounds(visibleIndex).toFloat();
            nameRow.setRight(button.getX() - 3.f);
            graphics.setColour(CanvasChromePalette::focus.withAlpha(0.16f));
            graphics.fillRoundedRectangle(button.expanded(2.f, 1.f), 3.f);
            graphics.setColour(CanvasChromePalette::focus);
            PresetBrowserPainting::drawFolder(graphics, button.withTrimmedRight(11.f));
            const auto arrow = juce::Point<float>(button.getRight() - 6.f, button.getCentreY());
            graphics.drawLine(arrow.x - 3.f, arrow.y - 1.5f, arrow.x, arrow.y + 1.5f, 1.2f);
            graphics.drawLine(arrow.x, arrow.y + 1.5f, arrow.x + 3.f, arrow.y - 1.5f, 1.2f);
        }
        graphics.setColour(CanvasChromePalette::text);
        graphics.setFont(juce::FontOptions().withPointHeight(12.f).withStyle("Bold"));
        graphics.drawText(record.name, nameRow, juce::Justification::centredLeft);
    }
}

void PresetCardGrid::mouseDown(const juce::MouseEvent& event) {
    dragFile = juce::File();
    const int hit = indexAt(event.getPosition());
    if (hit < 0) {
        return;
    }
    if (!event.mods.isPopupMenu() && favoriteBounds(hit).contains(event.position) && onFavorite) {
        onFavorite(library[(size_t) indices[(size_t) hit]].file);
        return;
    }
    select(hit);
    const auto* record = selectedRecord();
    if (record == nullptr || !record->metadataReady || !onChoosePack) {
        return;
    }
    const auto target = packBounds(hit);
    if (event.mods.isPopupMenu() || target.contains(event.getPosition())) {
        onChoosePack(event.mods.isPopupMenu() ? juce::Rectangle<int>(event.x, event.y, 1, 1) : target);
    } else if (event.mods.isLeftButtonDown()) {
        dragFile = record->file;
    }
}

void PresetCardGrid::mouseDrag(const juce::MouseEvent& event) {
    if (dragFile == juce::File() || event.getDistanceFromDragStart() < 5) {
        return;
    }
    auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this);
    if (container != nullptr && !container->isDragAndDropActive() && selectedRecord() != nullptr
            && dragFile == selectedRecord()->file) {
        auto preview = createComponentSnapshot(selectedBounds(), true, 2.f);
        container->startDragging(dragFile.getFullPathName(), this, juce::ScaledImage(preview, 2.0));
        dragFile = juce::File();
    }
}

void PresetCardGrid::mouseDoubleClick(const juce::MouseEvent& event) {
    const int hit = indexAt(event.getPosition());
    if (hit < 0) {
        return;
    }
    if (event.mods.isPopupMenu() || favoriteBounds(hit).contains(event.position)
            || packBounds(hit).contains(event.getPosition())) {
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
    if (favorites == nullptr) {
        return {};
    }
    const auto card = cardBounds(visibleIndex).toFloat();
    return { card.getX() + (float) cardInset,
            card.getBottom() - cardInset - 20.f, 20.f, 20.f };
}

juce::Rectangle<int> PresetCardGrid::packBounds(int visibleIndex) const {
    return cardBounds(visibleIndex).reduced(cardInset).removeFromBottom(20).removeFromRight(32);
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

}
