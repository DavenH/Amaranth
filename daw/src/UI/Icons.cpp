#include "UI/Icons.h"
#include "UI/Palette.h"

namespace Daw {
using namespace juce;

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
