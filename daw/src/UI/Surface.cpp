#include <UI/HeadingFont.h>
#include "UI/NoteReview.h"
#include "UI/SampleBrowser.h"
#include "UI/Workspace.h"
#include "UI/ConnectionPanel.h"

namespace Daw {

using namespace juce;

namespace {
constexpr int shadowMargin = 5;
constexpr int tipPadding = 9;
constexpr int shortcutGap = 18;

struct Tip {
    Tip(const String& text, const Font& font) :
            label           (text.upToFirstOccurrenceOf("\t", false, false))
        ,   shortcut        (text.fromFirstOccurrenceOf("\t", false, false))
        ,   shortcutWidth   (GlyphArrangement::getStringWidthInt(font, shortcut))
    {}

    String label;
    String shortcut;
    int shortcutWidth;
};
}

Workspace::Area Workspace::Style::getTooltipBounds(const String& text, Point<int> anchor, Area parent) {
    const Tip tip(text, tipFont);
    const int width = GlyphArrangement::getStringWidthInt(tipFont, tip.label) + 2 * (tipPadding + shadowMargin)
            + (tip.shortcutWidth ? shortcutGap + tip.shortcutWidth : 0);
    constexpr int height = 26 + 2 * shadowMargin;
    constexpr int gap = 6 - shadowMargin;
    auto target = owner.controlHover;
    if (target.isEmpty() || owner.getTooltip() != text) {
        auto* control = owner.getComponentAt(anchor);
        if (!control || control == &owner) {
            return {};
        }
        // A slider's value label shares its tooltip with the full control.
        if (auto* slider = control->findParentComponentOfClass<Slider>()) {
            control = slider;
        }
        const auto bounds = control == &owner.steps ? owner.steps.hoverTip().bounds : control->getLocalBounds();
        target = owner.getLocalArea(control, bounds);
        if (auto* editor = dynamic_cast<Amaranth::PresetMidiEditor*>(control)) {
            target = owner.getLocalArea(editor, editor->toolbarTipBounds());
        } else if (auto* review = dynamic_cast<NoteReview*>(control)) {
            target = owner.getLocalArea(review, review->hoverBounds());
        } else if (auto* history = control->findParentComponentOfClass<EditHistory>()) {
            if (const auto mark = history->hoverBounds(); !mark.isEmpty()) {
                target = owner.getLocalArea(history, mark);
            }
        }
    }
    if (owner.rail.contains(target)) {
        return Area(target.getX() - width - gap, target.getCentreY() - height / 2, width, height)
                .constrainedWithin(parent);
    }
    const int above = target.getY() - height - gap;
    const int y = above >= parent.getY() ? above : target.getBottom() + gap;
    return Area(target.getCentreX() - width / 2, y, width, height).constrainedWithin(parent);
}

static void drawColumns(Graphics& g, Rectangle<int> bounds, const PopupMenu::Item& item,
        const Font& font, Colour detailColour) {
    const auto detailFont = font.withHeight(jmin(15.f, font.getHeight()));
    const int labelWidth = GlyphArrangement::getStringWidthInt(font, item.text) + 10;
    const int available = bounds.getWidth() - jmin(bounds.getWidth() / 3, labelWidth);
    const int width = GlyphArrangement::getStringWidthInt(detailFont, item.shortcutKeyDescription) + 1;
    const auto trailing = bounds.removeFromRight(jmin(available, width));
    g.setFont(font);
    g.drawText(item.text, bounds.withTrimmedRight(10), Justification::centredLeft);
    g.setColour(detailColour);
    g.setFont(detailFont);
    g.drawText(item.shortcutKeyDescription, trailing, Justification::centredRight);
}

void Workspace::Style::drawLabel(Graphics& g, Label& label) {
    if (auto* box = dynamic_cast<ComboBox*>(label.getParentComponent()); box && !box->isTextEditable()) {
        const int selected = box->getSelectedIdAsValue().getValue();
        PopupMenu::MenuItemIterator items(*box->getRootMenu());
        while (items.next()) {
            const auto& item = items.getItem();
            if (item.itemID != selected) {
                continue;
            }
            if (item.shortcutKeyDescription.isNotEmpty()) {
                g.setColour(label.findColour(Label::textColourId));
                drawColumns(g, label.getBorderSize().subtractedFrom(label.getLocalBounds()), item,
                        label.getFont(), owner.palette.mutedText);
                return;
            }
            break;
        }
    }
    LookAndFeel_V4::drawLabel(g, label);
}

void Workspace::Style::drawPopupMenuItemWithOptions(Graphics& g, const Area& area, bool highlighted,
        const PopupMenu::Item& item, const PopupMenu::Options& options) {
    const auto& detail = item.shortcutKeyDescription;
    if (detail.isEmpty() || item.commandManager || item.image) {
        LookAndFeel_V4::drawPopupMenuItemWithOptions(g, area, highlighted, item, options);
        return;
    }
    // Let JUCE paint the full highlight, tick and submenu arrow before laying out the two columns.
    drawPopupMenuItem(g, area, false, item.isEnabled, highlighted, item.isTicked, item.subMenu != nullptr,
            {}, {}, nullptr, item.colour.isTransparent() ? nullptr : &item.colour);
    const float iconWidth = (area.getHeight() - 2) / 1.3f;
    const auto font = getPopupMenuFont();
    const auto bounds = area.withTrimmedLeft(6 + roundToInt(iconWidth)).withTrimmedRight(20);
    const auto ink = highlighted && item.isEnabled ? owner.palette.text.withAlpha(.78f) : owner.palette.mutedText;
    drawColumns(g, bounds, item, font.withHeight(jmin(font.getHeight(), iconWidth)), ink);
}

void Workspace::Style::drawTooltip(Graphics& g, const String& text, int width, int height) {
    const auto face = Area(width, height).reduced(shadowMargin);
    DropShadow(Colours::black.withAlpha(0.2f), 4, { 0, 1 }).drawForRectangle(g, face);
    g.setColour(Colour(0xff111923));
    g.fillRoundedRectangle(face.toFloat(), 4.f);
    g.setColour(Colours::white);
    g.setFont(tipFont);
    const Tip tip(text, tipFont);
    auto content = face.reduced(tipPadding, 0);
    if (tip.shortcutWidth) {
        g.setColour(Colour(0xffa3b2bf));
        g.drawText(tip.shortcut, content.removeFromRight(tip.shortcutWidth), Justification::centredRight);
        content.removeFromRight(shortcutGap);
        g.setColour(Colours::white);
    }
    g.drawText(tip.label, content, Justification::centredLeft);
}

void Workspace::PitchSlider::paint(Graphics& g) {
    const auto y = getHeight() * 0.5f;
    const auto zero = getPositionOfValue(0.);
    const auto x = getPositionOfValue(getValue());
    g.setColour(palette.border);
    g.fillRect(getPositionOfValue(getMinimum()), y - 1.5f,
            getPositionOfValue(getMaximum()) - getPositionOfValue(getMinimum()), 3.f);
    g.setColour(palette.strongBorder);
    g.fillRect(zero - 0.5f, y - 6.f, 1.f, 12.f);
    g.setColour(palette.copper);
    g.fillRect(jmin(x, zero), y - 1.5f, std::abs(x - zero), 3.f);
    paintFaderThumb(g, { x, y }, FaderAxis::Horizontal, palette, isMouseOverOrDragging() ? palette.copper : palette.text);
}

void Workspace::applyTheme(bool light) {
    palette = Theme(light);
    session.setEditorTheme(light);
    using ColourRole = LookAndFeel_V4::ColourScheme::UIColour;
    style.getCurrentColourScheme().setUIColour(ColourRole::widgetBackground, palette.surface);
    style.getCurrentColourScheme().setUIColour(ColourRole::outline, palette.border);
    style.setColour(TextButton::buttonColourId, palette.surface);
    style.setColour(TextButton::buttonOnColourId, palette.areaSelection);
    style.setColour(TextButton::textColourOffId, palette.text);
    style.setColour(TextButton::textColourOnId, palette.text);
    style.setColour(Label::textColourId, palette.text);
    style.setColour(PopupMenu::backgroundColourId, palette.surface);
    style.setColour(PopupMenu::textColourId, palette.text);
    style.setColour(PopupMenu::headerTextColourId, palette.copper);
    style.setColour(PopupMenu::highlightedBackgroundColourId, palette.areaSelection);
    style.setColour(PopupMenu::highlightedTextColourId, palette.text);
    pitchSlider.setColour(Slider::textBoxTextColourId, palette.text);
    pitchSlider.setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    pitchSlider.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    tempo.setColour(TextEditor::textColourId, palette.text);
    tempo.setColour(TextEditor::backgroundColourId, palette.insetBackground);
    tempo.setColour(TextEditor::focusedOutlineColourId, palette.copper);
    tempo.setColour(TextEditor::highlightColourId, palette.areaSelection);
    tempo.setColour(TextEditor::highlightedTextColourId, palette.text);
    tempo.setColour(CaretComponent::caretColourId, palette.text);
    tempo.setColour(TextEditor::outlineColourId, Colours::transparentBlack);
    tempo.applyFontToAllText(tempo.getFont());
    render.setColour(TextButton::buttonColourId, palette.areaSelection);
    variation.setColour(TextButton::buttonColourId, palette.raisedSurface);
    play.setColour(TextButton::textColourOffId, palette.copper);
    if (browser) {
        browser->setTheme(palette);
    }
    connections->refresh();
    idleRoll.setPalette(palette);
    pad.setTheme(palette);
    recorder.setTheme(palette);
    if (roll) {
        roll->setPalette(palette);
    }
    updateSignals();
    sendLookAndFeelChange();
    resized();
}

Image Workspace::makeTexture() {
    constexpr int size = 512;
    Random random(0xa17a);
    Image tile(Image::ARGB, size, size, true);
    Image::BitmapData pixels(tile, Image::BitmapData::writeOnly);
    // Sparse clusters of dark grains and lighter flecks on transparent stone.
    for (int i = 0; i < 6200; ++i) {
        const int x = random.nextInt(size);
        const int y = random.nextInt(size);
        const auto mineral = random.nextBool() ? Colour(0xff21170f) : Colour(0xffffeed2);
        const int strength = random.nextInt(10) == 0 ? 85 : 36;
        for (int j = 0; j < 9; ++j) {
            pixels.setPixelColour((x + random.nextInt(13)) % size, (y + random.nextInt(5)) % size,
                    mineral.withAlpha((uint8) random.nextInt(strength)));
        }
    }
    return tile;
}

void Workspace::paintTexture(Graphics& g, Area area) const {
    Graphics::ScopedSaveState save(g);
    g.setTiledImageFill(texture, 0, 0, 0.76f);
    g.fillRect(area);
}

void Workspace::paintBrand(Graphics& g) const {
    static const auto folded = std::array {
        Drawable::parseSVGPath("M4 45C4 22 20 6 43 6H97L87 23H43Q21 23 4 45Z"),
        Drawable::parseSVGPath("M4 53Q18 29 44 29H84L76 42H38L96 52Q82 76 56 76H16L24 63H62Z"),
        Drawable::parseSVGPath("M96 60C96 83 80 99 57 99H3L13 82H57Q79 82 96 60Z")
    };
    static const auto mesa = std::array {
        Drawable::parseSVGPath("M1 8 L5 2 H24 L20 8 Z"),
        Drawable::parseSVGPath("M1 10 H14 L24 16 H11 Z"),
        Drawable::parseSVGPath("M1 24 L5 18 H24 L20 24 Z")
    };
    const auto& mark = palette.mesa ? mesa : folded;
    const auto position = AffineTransform::scale(palette.mesa ? 1.f : 0.25f).translated(12.f, 9.f);
    for (int i = 0; i < 3; ++i) {
        g.setColour(palette.tracks[i == 0 ? 0 : 3 - i]);
        g.fillPath(mark[i], position);
    }
}

}
