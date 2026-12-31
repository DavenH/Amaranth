#include <algorithm>

#include "UI/WorkspaceDock.h"

#include <UI/HeadingFont.h>
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/CanvasUtilityDock.h"

namespace CycleV2 {

namespace {

class WorkspaceMenuStyle final : public juce::LookAndFeel_V4 {
public:
    WorkspaceMenuStyle() {
        setColour(juce::PopupMenu::backgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::PopupMenu::textColourId, CanvasChromePalette::text);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colours::transparentBlack);
    }

    juce::Font getPopupMenuFont() override {
        return Amaranth::headingFont(17.5f);
    }

    int getPopupMenuBorderSize() override { return 4; }

    void getIdealPopupMenuItemSize(const juce::String& text, bool separator, int,
            int& width, int& height) override {
        LookAndFeel_V4::getIdealPopupMenuItemSize(text, separator, 28, width, height);
        height = separator ? 9 : 28;
        width = juce::jmax(174, width);
    }

    void drawPopupMenuBackground(juce::Graphics& graphics, int width, int height) override {
        const auto bounds = juce::Rectangle<int>(width, height).toFloat().reduced(0.5f);
        graphics.setColour(CanvasChromePalette::raisedSurface);
        graphics.fillRoundedRectangle(bounds, 6.f);
        graphics.setColour(juce::Colour(0xff455362));
        graphics.drawRoundedRectangle(bounds, 6.f, 1.f);
    }

    void drawPopupMenuItem(juce::Graphics& graphics, const juce::Rectangle<int>& area,
            bool separator, bool active, bool highlighted, bool ticked, bool subMenu,
            const juce::String& text, const juce::String& shortcut,
            const juce::Drawable* icon, const juce::Colour* colour) override {
        if (active && highlighted && !separator) {
            graphics.setColour(juce::Colour(0xff364756));
            graphics.fillRoundedRectangle(area.toFloat(), 4.f);
        }
        LookAndFeel_V4::drawPopupMenuItem(graphics, area, separator, active, highlighted,
                ticked, subMenu, text, shortcut, icon, colour);
    }
};

}

juce::LookAndFeel& WorkspaceDock::menuLookAndFeel() {
    static WorkspaceMenuStyle style;
    return style;
}

void WorkspaceDock::paintSectionLabel(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds,
        const juce::String& text) {
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.setFont(Amaranth::headingFont(14.5f));
    graphics.drawText(text.toUpperCase(), bounds, juce::Justification::centred);
}

void WorkspaceDock::paintIcon(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds,
        WorkspaceDockIcon icon) {
    const float centreX = bounds.getCentreX();
    const float centreY = bounds.getCentreY();
    juce::Path path;
    if (icon == WorkspaceDockIcon::Add) {
        path.startNewSubPath(centreX - 5.f, centreY);
        path.lineTo(centreX + 5.f, centreY);
        path.startNewSubPath(centreX, centreY - 5.f);
        path.lineTo(centreX, centreY + 5.f);
    } else {
        const float direction = icon == WorkspaceDockIcon::ChevronRight ? 1.f : -1.f;
        path.startNewSubPath(centreX - 3.f * direction, centreY - 5.f);
        path.lineTo(centreX + 3.f * direction, centreY);
        path.lineTo(centreX - 3.f * direction, centreY + 5.f);
    }
    graphics.strokePath(path, juce::PathStrokeType(
            1.8f,
            juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
}

WorkspaceDockLayout WorkspaceDock::layout(juce::Rectangle<float> workspace) {
    auto tools = workspace.withTrimmedTop(CanvasUtilityDock::preferredKeyboardHeight);
    tools.setHeight(juce::jmin(toolsHeight, tools.getHeight()));
    const float width = juce::jlimit(390.f, 540.f, workspace.getWidth() * 0.5f);
    const auto menus = tools.removeFromLeft(width);
    return { workspace, workspace, menus, tools };
}

GuideStripLayout WorkspaceDock::guideStrip(juce::Rectangle<float> workspace, int count) {
    auto strip = layout(workspace).guides.reduced(0.f, 6.f);
    strip.removeFromRight(12.f);
    const auto add = strip.removeFromRight(25.f);
    strip.removeFromRight(6.f);

    constexpr float headingWidth = 82.f;
    constexpr float gap = 3.f;
    const float available = juce::jmax(0.f, strip.getWidth() - headingWidth);
    const float width = juce::jlimit(20.f, 86.f, (available + gap) / juce::jmax(1, count) - gap);
    const float stride = width + gap;
    const float content = juce::jmax(0.f, count * stride - gap);
    const auto visible = strip.removeFromRight(juce::jmin(content, available));
    const auto heading = strip.removeFromRight(headingWidth);
    return { heading, visible, add, width, stride, juce::jmax(0.f, content - available) };
}

juce::Rectangle<float> GuideStripLayout::tile(int index, float offset) const {
    return visible.withWidth(width).translated(index * stride - juce::jlimit(0.f, maximumOffset, offset), 0.f);
}

float GuideStripLayout::reveal(int index, float offset) const {
    const auto bounds = tile(index, offset);
    const float shift = juce::jmin(0.f, bounds.getX() - visible.getX())
            + juce::jmax(0.f, bounds.getRight() - visible.getRight());
    return juce::jlimit(0.f, maximumOffset, offset + shift);
}

juce::Rectangle<float> WorkspaceDock::editorAvailableBounds(const WorkspaceDockLayout& layout) {
    return layout.content.withTop(layout.guides.getBottom());
}

bool WorkspaceDock::isOverlayComponentVisible(
        juce::Rectangle<float> componentBounds,
        juce::Rectangle<float> overlayBounds) {
    return overlayBounds.isEmpty() || !overlayBounds.intersects(componentBounds);
}

WorkspaceDockFocus WorkspaceDock::advanceFocus(
        const std::vector<WorkspaceDockFocus>& order,
        const WorkspaceDockFocus& current,
        int direction) {
    if (order.empty()) {
        return {};
    }

    const auto found = std::find(order.begin(), order.end(), current);
    if (found == order.end()) {
        return direction < 0 ? order.back() : order.front();
    }

    const int currentIndex = (int) std::distance(order.begin(), found);
    const int count = (int) order.size();
    const int nextIndex = (currentIndex + (direction < 0 ? count - 1 : 1)) % count;
    return order[(size_t) nextIndex];
}

void WorkspaceDock::paintIconButton(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds,
        WorkspaceDockIcon icon,
        bool focused) {
    const auto colours = CanvasChromePalette::control(focused
            ? CanvasChromeControlState::Focused
            : CanvasChromeControlState::Resting);
    graphics.setColour(colours.surface);
    graphics.fillRoundedRectangle(bounds, CanvasChromeMetrics::controlCornerRadius);
    graphics.setColour(colours.border);
    graphics.drawRoundedRectangle(
            bounds,
            CanvasChromeMetrics::controlCornerRadius,
            focused
                    ? CanvasChromeMetrics::focusRingWidth
                    : CanvasChromeMetrics::restingBorderWidth);
    graphics.setColour(colours.text);
    paintIcon(graphics, bounds, icon);
}

void WorkspaceDock::paintTileChrome(
        juce::Graphics& graphics,
        juce::Rectangle<float> tile,
        bool selected,
        bool hovered,
        bool focused) {
    graphics.setColour(CanvasChromePalette::insetBackground);
    graphics.fillRoundedRectangle(tile, CanvasChromeMetrics::tileCornerRadius);

    const bool active = selected || hovered || focused;
    const juce::Colour border = active
            ? CanvasChromePalette::selectionOutline
            : CanvasChromePalette::border.withAlpha(0.56f);
    graphics.setColour(border);
    graphics.drawRoundedRectangle(
            tile,
            CanvasChromeMetrics::tileCornerRadius,
            active
                    ? CanvasChromeMetrics::activeBorderWidth
                    : CanvasChromeMetrics::restingBorderWidth);
    if (focused) {
        graphics.setColour(CanvasChromePalette::focus.withAlpha(0.9f));
        graphics.drawRoundedRectangle(
                tile.reduced(3.f),
                CanvasChromeMetrics::controlCornerRadius,
                CanvasChromeMetrics::focusRingWidth);
    }

    if (selected) {
        graphics.setColour(CanvasChromePalette::selectionOutline.withAlpha(0.16f));
        graphics.drawRoundedRectangle(
                tile.expanded(2.f),
                CanvasChromeMetrics::tileCornerRadius + 2.f,
                2.f);
    }
}


}
