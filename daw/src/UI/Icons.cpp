#include "UI/Icons.h"
#include "UI/Palette.h"

namespace Daw {
using namespace juce;
namespace {

struct Glyph {
    const char* label;
    const char* path;
    bool solid = false;
};

// SVG paths occupy 16 units on a 20-unit canvas, centred in a 30 x 28 button.
constexpr Glyph glyphs[] {
    { "Undo", "M7 3 L2.5 7.5 L7 12 M3 7.5 H12 Q17 7.5 17 12.5 V16" },
    { "Redo", "M13 3 L17.5 7.5 L13 12 M17 7.5 H8 Q3 7.5 3 12.5 V16" },
    { "Return to start\tEnter", "M3 3 H5 V17 H3 Z M16 3 L6 10 L16 17 Z", true },
    { "Play\tSpace", "M5 2.5 L17 10 L5 17.5 Z", true },
    { "Pause\tSpace", "M4 3 H8 V17 H4 Z M12 3 H16 V17 H12 Z", true },
    { "Stop", "M5 4 H15 Q16 4 16 5 V15 Q16 16 15 16 H5 Q4 16 4 15 V5 Q4 4 5 4 Z", true },
    { "Loop\tL", "M2.5 10 V8 Q2.5 5 6 5 H16 L13 2 M16 5 L13 8 M17.5 10 V12 Q17.5 15 14 15 H4 L7 12 M4 15 L7 18" },
    { "Zoom out\t-", "M14 8 A6 6 0 1 1 2 8 A6 6 0 1 1 14 8 Z M12.5 12.5 L18 18 M5.5 8 H10.5" },
    { "Zoom in\t+", "M14 8 A6 6 0 1 1 2 8 A6 6 0 1 1 14 8 Z M12.5 12.5 L18 18 M5.5 8 H10.5 M8 5.5 V10.5" },
    { "Expand piano roll\tF", "M3 8 V3 H8 M12 3 H17 V8 M17 12 V17 H12 M8 17 H3 V12" },
    { "Restore arrangement\tF", "M8 3 V8 H3 M17 8 H12 V3 M12 17 V12 H17 M3 12 H8 V17" },
    { "Show velocity", "M4 17 V9 M2 9 H6 M10 17 V3 M8 3 H12 M16 17 V6 M14 6 H18" },
    { "Show modulation and controllers", "M2 14 L7 6 L13 13 L18 5 M5.5 6 H8.5 M11.5 13 H14.5" },
    { "Expand mixer", "M2 3 V17 M6 5 L11 10 L6 15 M12 5 L17 10 L12 15" },
    { "Compact mixer", "M18 3 V17 M14 5 L9 10 L14 15 M8 5 L3 10 L8 15" },
    { "Snap to sixteenths", "M3 3 V11 A7 7 0 0 0 17 11 V3 H13 V11 A3 3 0 0 1 7 11 V3 Z M3 7 H7 M13 7 H17" },
    { "Clear notes and controllers", "M12 17 H7 L2 12 L12 2 L18 8 L9 17 M7 7 L13 13 M10 17 H18" },
    { "Arm automation\tR", "M10 3 A7 7 0 1 1 10 17 A7 7 0 1 1 10 3 Z", true },
    { "XY automation pad\tX", "M4 2.5 H16 Q17.5 2.5 17.5 4 V16 Q17.5 17.5 16 17.5 H4 Q2.5 17.5 2.5 16 V4 Q2.5 2.5 4 2.5 Z "
            "M12 3 V5 M12 10 V17 M3 7.5 H9.5 M14.5 7.5 H17 M12 5 A2.5 2.5 0 1 1 12 10 A2.5 2.5 0 1 1 12 5 Z" },
    { "Simplify automation", "M4 15 C12 15 8 5 16 5 M2 13 H5 V16 H2 Z M15 4 H18 V7 H15 Z M3 5 H9" },
    { "Steps", "M2 3H6V7H2Z M8 3H12V7H8Z M14 3H18V7H14Z M2 9H6V13H2Z M8 9H12V13H8Z M14 9H18V13H14Z M2 16H6V18H2Z M14 16H18V18H14Z", true }
};
static_assert(std::size(glyphs) == (size_t) Icon::Count);

const Path& artwork(Icon icon) {
    static const auto paths = [] {
        std::array<Path, std::size(glyphs)> result;
        for (size_t i = 0; i < result.size(); ++i) {
            result[i] = Drawable::parseSVGPath(glyphs[i].path);
        }
        return result;
    }();
    return paths[(size_t) icon];
}

}

void paintFaderThumb(Graphics& g, Point<float> centre, FaderAxis axis, const Theme& palette, Colour fill) {
    const auto bounds = [=](float along, float across) {
        const bool horizontal = axis == FaderAxis::Horizontal;
        return Rectangle<float>(horizontal ? along : across, horizontal ? across : along).withCentre(centre);
    };
    g.setColour(fill);
    g.fillRoundedRectangle(bounds(14.f, 11.f), 5.5f);
    g.setColour(palette.surface);
    g.fillRect(bounds(1.5f, 7.f));
}

IconButton::IconButton(Icon icon) {
    show(icon);
}

void IconButton::show(Icon icon) {
    if (symbol != icon) {
        symbol = icon;
        String tip = glyphs[(size_t) symbol].label;
        setName(tip.upToFirstOccurrenceOf("\t", false, false));
        setTitle(getName());
        if (icon == Icon::Undo || icon == Icon::Redo) {
            const int shift = icon == Icon::Redo ? ModifierKeys::shiftModifier : 0;
            tip += "\t" + KeyPress('Z', ModifierKeys::commandModifier | shift, 0).getTextDescriptionWithIcons();
        }
        setTooltip(icon == Icon::Stop ? String() : tip);
        repaint();
    }
}

void IconButton::paintButton(Graphics& g, bool over, bool down) {
    const bool active = getToggleState();
    if (isColourSpecified(buttonColourId)) {
        getLookAndFeel().drawButtonBackground(g, *this, findColour(active ? buttonOnColourId : buttonColourId), over, down);
    } else if (active || over || down) {
        g.setColour(active ? findColour(buttonOnColourId) : findColour(textColourOffId).withAlpha(down ? 0.22f : 0.12f));
        g.fillRoundedRectangle(getLocalBounds().reduced(1).toFloat(), 5.f);
    }
    g.setColour(findColour(textColourOffId).withMultipliedAlpha(isEnabled() ? 1.f : 0.4f));
    const auto origin = AffineTransform::translation((getWidth() - 20) * 0.5f, (getHeight() - 20) * 0.5f);
    if (glyphs[(size_t) symbol].solid) {
        g.fillPath(artwork(symbol), origin);
    } else {
        g.strokePath(artwork(symbol), PathStrokeType(1.65f, PathStrokeType::curved, PathStrokeType::rounded), origin);
    }
}

SignalSelector::SignalSelector(Rectangle<int> header, bool master) {
    if (!header.isEmpty()) {
        bounds = { header.getRight() - 6 - width, header.getCentreY() + (master ? -10 : 1), width, 21 };
    }
}

SignalMode SignalSelector::at(Point<int> point) const {
    jassert(bounds.contains(point));
    return (SignalMode) ((point.x - bounds.getX()) / (width / 3));
}

Rectangle<int> SignalSelector::segment(SignalMode mode) const {
    return bounds.withWidth(width / 3).translated((int) mode * (width / 3), 0);
}

Rectangle<int> SignalSelector::hover(Point<int> point, String& hint) const {
    const auto mode = at(point);
    switch (mode) {
        case SignalMode::Off:      hint = "Hide signal"; break;
        case SignalMode::Waveform: hint = "Waveform density"; break;
        case SignalMode::Spectrum: hint = "Live spectrum"; break;
    }
    return segment(mode);
}

void SignalSelector::paint(Graphics& g, const Theme& palette, SignalMode active, Rectangle<int> hovered,
        Colour tint) const {
    static const Path icons[] {
        Drawable::parseSVGPath("M3.5 8 H12.5"),
        Drawable::parseSVGPath("M2 7 V9 M5 5 V11 M8 2 V14 M11 4 V12 M14 6.5 V9.5"),
        Drawable::parseSVGPath("M2 8 V13 M5 3 V13 M8 6 V13 M11 10 V13 M14 7 V13")
    };
    g.setColour(palette.insetBackground);
    g.fillRoundedRectangle(bounds.toFloat(), 3.f);
    for (auto mode : { SignalMode::Off, SignalMode::Waveform, SignalMode::Spectrum }) {
        const auto cell = segment(mode);
        const bool selected = active == mode;
        const auto fill = mode == SignalMode::Off ? palette.border : tint;
        if (selected || cell == hovered) {
            g.setColour(selected ? fill : palette.text.withAlpha(0.12f));
            g.fillRoundedRectangle(cell.toFloat().reduced(1.f), 3.f);
        }
        g.setColour(!selected ? palette.mutedText : mode == SignalMode::Off ? palette.text : palette.inkOn(fill));
        const auto centre = cell.toFloat().getCentre();
        g.strokePath(icons[(int) mode], PathStrokeType(1.7f, PathStrokeType::curved, PathStrokeType::rounded),
                AffineTransform::translation(centre.x - 8.f, centre.y - 8.f));
    }
}

}
