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
    { "Edit history", "M2 14 H13 M5 14 C10 14 7 5 13 5 M13 5 A2.25 2.25 0 1 0 17.5 5 A2.25 2.25 0 1 0 13 5 Z "
            "M13 14 A2.25 2.25 0 1 0 17.5 14 A2.25 2.25 0 1 0 13 14 Z" },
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
    { "Steps", "M2 3H6V7H2Z M8 3H12V7H8Z M14 3H18V7H14Z M2 9H6V13H2Z M8 9H12V13H8Z M14 9H18V13H14Z M2 16H6V18H2Z M14 16H18V18H14Z", true },
    { "Previous edit\tLeft", "M14 2.5 L6 10 L14 17.5" },
    { "Next edit\tRight", "M6 2.5 L14 10 L6 17.5" },
    { "Close comparison\tEsc", "M4 4 L16 16 M4 16 L16 4" },
    { "Audition history\tA", "M2.5 13 V10 A7.5 7.5 0 0 1 17.5 10 V13 M2.5 11 H6 V17 H4 Q2.5 17 2.5 15.5 Z "
            "M17.5 11 H14 V17 H16 Q17.5 17 17.5 15.5 Z" },
    { "Connections", "M2 8H6V12H2Z M14 2H18V6H14Z M14 14H18V18H14Z M6 10H10 M14 4H12Q10 4 10 6V14Q10 16 12 16H14" },
    { "Bypass connection", "M10 2V10 M5.5 4.8A7 7 0 1 0 14.5 4.8" },
    { "Gain", "M5 16 A7.5 7.5 0 1 1 15 16 M10 10.5 L13 7" },
    { "Notes", "M1.25 3.75 H18.75 V16.25 H13.75 V11.25 H15 V5 H11.25 V11.25 H12.5 V16.25 "
            "H7.5 V11.25 H8.75 V5 H5 V11.25 H6.25 V16.25 H1.25 Z", true },
    { "Slider", "M2 6 H18 M2 14 H18 M6 3.5 V8.5 M7.5 3.5 V8.5 M12.5 11.5 V16.5 M14 11.5 V16.5" },
    { "Edit", "M3 17 L4 12 L13.5 2.5 L17.5 6.5 L8 16 Z M11 5 L15 9" },
    { "Move clip", "M6 5 L2 10 L6 15 M14 5 L18 10 L14 15 M3 10 H17" },
    { "Branch from this point", "M3 3 V17 M3 14 C3 9 12 14 12 8 M12 2 V8 M9 5 H15 M1.5 17 H4.5" },
    { "Restore this point", "M2.5 4 V9 H7.5 M3 9 A7.25 7.25 0 1 1 4.5 14.5 M10 6 V10 L13 12" },
    { "Mute", "M2 7 H6 L11 3 V8 M11 13 V17 L6 13 H2 V7 M17 3 L4 17" },
    { "Solo", "M15 5 C13 1 5 2 5 6 C5 11 15 8 15 14 C15 18 7 19 4.5 15" },
    { "More actions", "M3 6 L10 11.5 L17 6 V8.5 L10 14 L3 8.5 Z", true }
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

void paintClipLink(Graphics& g, Point<float> centre) {
    static const auto chain = Drawable::parseSVGPath(
            "M5 3 H3.5 A3.5 3.5 0 0 0 3.5 10 H5 M9 3 H10.5 A3.5 3.5 0 0 1 10.5 10 H9 M4 6.5 H10");
    g.strokePath(chain, PathStrokeType(1.4f, PathStrokeType::curved, PathStrokeType::rounded),
            AffineTransform::translation(centre.x - 7.f, centre.y - 6.5f));
}

void paintComparisonMark(Graphics& g, const Theme& palette, Point<int> centre, int view, int width) {
    const auto icon = Rectangle<int>(width, roundToInt(width * .7f)).withCentre(centre).toFloat();
    if (view != 2) {
        const auto box = view == 1 ? icon.translated(-3.f, -2.f) : icon;
        Amaranth::PianoRollNote { box.reduced(1.f) }.outline(g, palette.periwinkle, 2.f);
    }
    if (view != 0) {
        const auto box = view == 1 ? icon.translated(3.f, 2.f) : icon;
        Amaranth::PianoRollNote { box }.fill(g, palette.master);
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
        if (icon == Icon::History) {
            tip += "\t" + KeyPress('H', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0).getTextDescriptionWithIcons();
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
    const auto centre = getLocalBounds().toFloat().getCentre();
    if (symbol == Icon::MoreActions && isConnectedOnLeft()) {
        // A split button's dropdown indicator sits just below the label's midline.
        paintIcon(g, symbol, centre.translated(0.f, 1.f), 16.f);
    } else {
        paintIcon(g, symbol, centre, 20.f);
    }
}

void paintIcon(Graphics& g, Icon symbol, Point<float> centre, float size) {
    const auto origin = AffineTransform::scale(size / 20.f).translated(centre.x - size * .5f, centre.y - size * .5f);
    if (glyphs[(size_t) symbol].solid) {
        g.fillPath(artwork(symbol), origin);
    } else {
        const float stroke = jmax(1.5f, 1.65f * size / 20.f);
        g.strokePath(artwork(symbol), PathStrokeType(stroke, PathStrokeType::curved, PathStrokeType::rounded), origin);
    }
}

void paintRotary(Graphics& g, Point<float> centre, float radius, float position,
        Slider::RotaryParameters arc, Colour outline, Colour accent, Colour ink, Colour background, bool active) {
    const float angle = jmap(position, arc.startAngleRadians, arc.endAngleRadians);
    const float stroke = jmin(3.f, radius * 0.14f);
    const auto ring = [&](float end, Colour colour) {
        Path path;
        path.addCentredArc(centre.x, centre.y, radius, radius, 0.f, arc.startAngleRadians, end, true);
        g.setColour(colour);
        g.strokePath(path, PathStrokeType(stroke, PathStrokeType::curved, PathStrokeType::rounded));
    };
    ring(arc.endAngleRadians, outline);
    ring(angle, accent);
    const auto face = Rectangle<float>(2.f * radius, 2.f * radius).withCentre(centre).reduced(stroke * 1.5f);
    g.setColour(background);
    g.fillEllipse(face);
    g.setColour(active ? accent : outline);
    g.drawEllipse(face, 1.f);
    g.setColour(ink);
    g.drawLine({ centre.getPointOnCircumference(radius * 0.28f, angle),
            centre.getPointOnCircumference(radius - jmin(8.f, radius * 0.32f), angle) }, stroke * (2.5f / 3.f));
}

}
