#include "UI/XYRecorder.h"
#include "UI/Palette.h"
#include "Midi/ControlCurve.h"

namespace Daw {

using namespace juce;

void XYRecorder::resized() {
    const int size = jmin(getHeight() - 92, getWidth() * 2 / 5 - 36);
    pad = Area(18, (getHeight() - size) / 2, size, size);
    arm.setBounds(10, 6, 30, 28);
    auto right = getLocalBounds().withTrimmedLeft(size + 50).withTrimmedRight(12);
    ruler = right.removeFromTop(32);
    right.removeFromBottom(10);
    axes[0].bounds = right.removeFromTop((right.getHeight() - 8) / 2);
    axes[1].bounds = right.withTrimmedTop(8);
    for (auto& axis : axes) {
        axis.selector.setBounds(axis.bounds.reduced(8).withSize(190, 26));
    }
    curves = {};
}

Point<float> XYRecorder::puck(double time) const {
    auto value = [time](const Axis& axis) {
        const auto& points = axis.take.points();
        if (!points.empty() && time >= points.front().timeSeconds) {
            return AutomationTake::valueAt(points, time);
        }
        return axis.lane.valueAt(time);
    };
    return pad.toFloat().getRelativePoint(value(axes[0]) / 127.f, 1.f - value(axes[1]) / 127.f);
}

void XYRecorder::paintPad(Graphics& g) {
    const bool armed = arm.getToggleState();
    const int width = pad.getRight() + 18;
    g.setTiledImageFill(texture, 0, 0, 1.f);
    g.fillRect(0, 0, width, getHeight());
    g.setColour(palette.divider);
    g.fillRect(width, 0, 3, getHeight());
    g.setFont(FontOptions(14.f, Font::bold));
    g.setColour(palette.text);
    g.drawText(track["name"].toString(), 46, 6, width - 140, 28, Justification::centredLeft);
    g.setColour(armed ? palette.destructive : palette.navigationAccent);
    g.setFont(FontOptions(12.f, Font::bold));
    g.drawText(armed ? active ? "RECORDING" : "ARMED" : active ? "AUDITION" : "READ",
            width - 95, 6, 84, 28, Justification::centredRight);
    const auto grid = pad.toFloat();
    g.setColour(palette.restingControlSurface);
    g.fillRoundedRectangle(grid.expanded(8.f), 6.f);
    for (int i = 0; i <= 16; ++i) {
        g.setColour(i == 8 ? palette.strongBorder.withAlpha(0.62f)
                : palette.border.withAlpha(i % 4 ? 0.4f : 0.87f));
        const auto p = grid.getRelativePoint(i / 16.f, i / 16.f).roundToInt();
        g.drawVerticalLine(p.x, grid.getY(), grid.getBottom());
        g.drawHorizontalLine(p.y, grid.getX(), grid.getRight());
    }
    const auto point = grid.getRelativePoint(axes[0].value / 127.f, 1.f - axes[1].value / 127.f);
    if (!active || armed) {
        const auto now = seconds();
        auto previous = point;
        for (int i = 1; i <= 48; ++i) {
            const auto time = now - i / 48.;
            if (time < 0. || (active && time < axes[0].take.points().front().timeSeconds)) {
                break;
            }
            const auto p = puck(time);
            g.setColour(palette.text.withAlpha((48 - i) / 60.f));
            g.drawLine({ previous, p }, 2.f);
            previous = p;
        }
    }
    g.setColour(palette.copper.withAlpha(0.65f));
    g.drawLine(point.x, grid.getY(), point.x, grid.getBottom());
    g.setColour(palette.focus.withAlpha(0.65f));
    g.drawLine(grid.getX(), point.y, grid.getRight(), point.y);
    g.setColour(palette.text.withAlpha(0.14f));
    g.fillEllipse(point.x - 12, point.y - 12, 24, 24);
    g.setColour(palette.divider);
    g.fillEllipse(point.x - 8, point.y - 8, 16, 16);
    g.setColour(palette.text);
    g.fillEllipse(point.x - 5, point.y - 5, 10, 10);
    for (int i = 0; i < 2; ++i) {
        const auto box = Area(10 + i * (width - 14) / 2, getHeight() - 34, (width - 26) / 2, 26);
        g.setColour(palette.surface);
        g.fillRoundedRectangle(box.toFloat(), 4.f);
        g.setColour(i == 0 ? palette.copper : palette.focus);
        g.setFont(FontOptions(14.f, Font::bold));
        g.drawText(i == 0 ? "X" : "Y", box.reduced(7, 0), Justification::centredLeft);
        g.drawText(String(axes[i].value), box.reduced(7, 0), Justification::centredRight);
        if (box.getWidth() >= 106) {
            g.setFont(FontOptions(13.f));
            g.setColour(palette.navigationAccent);
            const auto label = box.getWidth() > 155 ? controllerLabel(cc[i], true) : "CC " + String(cc[i]);
            g.drawText(label, box.withTrimmedLeft(26).withTrimmedRight(39), Justification::centredLeft);
        }
    }
}

void XYRecorder::paintCurves(Graphics& g) {
    for (int i = 0; i < 2; ++i) {
        const auto grid = axes[i].bounds.toFloat().reduced(0, 8);
        const auto colour = i == 0 ? palette.copper : palette.focus;
        for (const auto& region : axes[i].lane.regions()) {
            const auto start = region.seconds.getStart();
            const auto& points = region.points;
            if (points.empty() || region.seconds.getEnd() <= window.getStart() * scale
                    || start >= window.getEnd() * scale) {
                continue;
            }
            Graphics::ScopedSaveState save(g);
            auto x = [&](double local) {
                return grid.getX() + grid.getWidth() * (float) (((start + local) / scale - window.getStart()) / window.getLength());
            };
            const float left = x(0.);
            const float right = x(region.seconds.getLength());
            g.reduceClipRegion(grid.expanded(0, 7).withX(left).withRight(right).getSmallestIntegerContainer());
            auto pos = [&](const auto& p) {
                return Point<float>(x(p.timeSeconds), grid.getBottom() - grid.getHeight() * p.value / 127.f);
            };
            Path path;
            path.startNewSubPath(left, pos(points.front()).y);
            double bend = 0.;
            double skew = 0.;
            for (const auto& p : points) {
                Amaranth::ControlCurve::append(path, pos(p), bend, skew);
                bend = p.curve;
                skew = p.skew;
            }
            path.lineTo(right, pos(points.back()).y);
            g.setColour(colour);
            g.strokePath(path, PathStrokeType(1.8f));
            float last = grid.getX() - 12.f;
            for (const auto& p : points) {
                const auto pt = pos(p);
                if (pt.x >= last + 10.f && pt.x <= grid.getRight()) {
                    last = pt.x;
                    g.setColour(palette.surface);
                    g.fillEllipse(pt.x - 3.6f, pt.y - 3.6f, 7.2f, 7.2f);
                    g.setColour(colour);
                    g.fillEllipse(pt.x - 2.3f, pt.y - 2.3f, 4.6f, 4.6f);
                }
            }
        }
    }
}

void XYRecorder::paintLane(Graphics& g, int i) {
    auto& axis = axes[i];
    const auto box = axis.bounds.toFloat();
    const auto grid = box.reduced(0, 8);
    const auto colour = i == 0 ? palette.copper : palette.focus;
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(axis.bounds);
    g.setColour(palette.raisedSurface);
    g.fillRoundedRectangle(box, 5.f);
    auto x = [&](double beat) {
        return box.getX() + (float) ((beat - window.getStart()) / window.getLength()) * box.getWidth();
    };
    double step = 0.25;
    while (step * box.getWidth() / window.getLength() < 10.) {
        step *= 2.;
    }
    for (double beat = std::ceil(window.getStart() / step) * step; beat < window.getEnd(); beat += step) {
        const int tick = roundToInt(beat * 4.);
        g.setColour(tick % 16 == 0 ? palette.strongBorder.withAlpha(0.48f)
                : palette.border.withAlpha(tick % 4 == 0 ? 0.85f : 0.4f));
        g.drawVerticalLine(roundToInt(x(beat)), box.getY(), box.getBottom());
    }
    for (int j = 0; j <= 8; ++j) {
        g.setColour(palette.border.withAlpha(j == 4 ? 1.f : 0.52f));
        g.drawHorizontalLine(roundToInt(grid.getY() + grid.getHeight() * j / 8.f), grid.getX(), grid.getRight());
    }
    const auto& points = axis.take.points();
    {
        Graphics::ScopedSaveState original(g);
        if (!points.empty()) {
            const float from = x(points.front().timeSeconds / scale);
            const float to = x(seconds() / scale);
            const auto span = box.withX(from).withRight(to).getSmallestIntegerContainer();
            g.setColour(colour.withAlpha(0.08f));
            g.fillRect(span);
            g.excludeClipRegion(span);
        }
        g.setOpacity(1.f);
        g.drawImageTransformed(curves, AffineTransform::scale(1.f / imageScale)
                .translated((float) ruler.getX(), (float) ruler.getBottom()));
    }
    const float now = x(session.audio().position);
    const float value = grid.getBottom() - axis.value * grid.getHeight() / 127.f;
    if (!points.empty()) {
        axis.trace.paint(g, points, grid, { window.getStart() * scale, window.getEnd() * scale }, true);
        g.setColour(palette.destructive);
        g.drawLine(x(points.back().timeSeconds / scale), value, now, value, 1.6f);
    }
    g.setColour(palette.text.withAlpha(0.6f));
    g.drawLine(now, box.getY(), now, box.getBottom());
    g.setColour(palette.divider);
    g.fillEllipse(now - 5, value - 5, 10, 10);
    g.setColour(colour);
    g.fillEllipse(now - 3.5f, value - 3.5f, 7, 7);
}

void XYRecorder::paint(Graphics& g) {
    g.fillAll(palette.surface);
    if (!track.isValid() || pad.isEmpty() || ruler.isEmpty()) {
        return;
    }
    paintPad(g);
    if (curves.isNull() || imageScale != g.getInternalContext().getPhysicalPixelScaleFactor()) {
        imageScale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const auto bounds = axes[0].bounds.getUnion(axes[1].bounds);
        curves = Image(Image::ARGB, roundToInt(bounds.getWidth() * imageScale),
                roundToInt(bounds.getHeight() * imageScale), true);
        Graphics layer(curves);
        layer.addTransform(AffineTransform::translation((float) -bounds.getX(), (float) -bounds.getY()).scaled(imageScale));
        paintCurves(layer);
    }
    paintLane(g, 0);
    paintLane(g, 1);
    g.setFont(FontOptions(13.f));
    g.setColour(palette.navigationAccent);
    double step = 1.;
    while (step * ruler.getWidth() / window.getLength() < 52.) {
        step *= 2.;
    }
    for (int beat = (int) (std::ceil(window.getStart() / step) * step); beat < window.getEnd(); beat += (int) step) {
        const int x = ruler.getX() + roundToInt((beat - window.getStart()) * ruler.getWidth() / window.getLength());
        const auto label = String(beat / 4 + 1) + "." + String(beat % 4 + 1);
        g.drawText(label, x + 2, 0, 54, 25, Justification::centredLeft);
        g.drawVerticalLine(x, 24, 30);
    }
    if (window.contains(session.audio().position.load())) {
        const float x = ruler.getX() + (float) ((session.audio().position - window.getStart()) / window.getLength()) * ruler.getWidth();
        Path head;
        head.addTriangle(x - 5, 23, x + 5, 23, x, 31);
        g.setColour(palette.text);
        g.fillPath(head);
    }
}

}
