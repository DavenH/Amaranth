#include "Waveform.h"

#include "UI/WaveformImage.h"

namespace Inlay {

using namespace juce;
using Amaranth::WaveformImage;

void Waveform::setZone(Zone* next) {
    zone = next;
    auto sample = next ? next->sample : nullptr;
    if (source != sample) {
        dragging = Handle::None;
        hover(Handle::None);
        // Rebuilding an attack leaves the source waveform unchanged.
        const bool same = sample && source && sample->overview.isValid() && sample->overview == source->overview;
        source = sample;
        if (!same) {
            stopTimer();
            image = {};
            shadow = {};
            pitch.clear();
            prepare();
        }
    }
    repaint();
}

void Waveform::resized() {
    // Stretch the previous density and halo until the host finishes resizing.
    if (source && source->frames) {
        startTimer(120);
    }
}

void Waveform::timerCallback() {
    if (!ComponentPeer::getCurrentModifiersRealtime().isAnyMouseButtonDown()) {
        stopTimer();
        prepare();
    }
}

Rectangle<float> Waveform::plotArea() const {
    return getLocalBounds().toFloat().withTrimmedTop(23.f).withTrimmedBottom(56.f)
            .reduced((float) WaveformImage::shadowMargin, 0.f);
}

float Waveform::xAt(int frame) const {
    const auto plot = plotArea();
    return plot.getX() + plot.getWidth() * frame / source->frames;
}

static String formatTime(double seconds, double interval, bool fixed) {
    const bool ms = interval < .1;
    const int decimals = ms && interval >= .001 ? 2 : 3;
    const String text(ms ? seconds * 1000. : seconds, decimals);
    return (fixed ? text : text.trimCharactersAtEnd("0").trimCharactersAtEnd(".")) + (ms ? " ms" : " s");
}

String Waveform::timeLabel(double seconds, double interval) {
    return formatTime(seconds, interval, false);
}

String Waveform::trimLabel(double seconds, double interval) {
    return formatTime(seconds, interval, true);
}

void Waveform::prepare() {
    const int serial = ++revision;
    const float scale = Component::getApproximateScaleFactorForComponent(this)
            * (getPeer() ? (float) getPeer()->getPlatformScaleFactor() : 1.f);
    const int width = roundToInt(plotArea().getWidth() * scale);
    const int height = roundToInt(plotArea().getHeight() * scale);
    if (width <= 0 || height < 2 || !source || !source->frames) {
        return;
    }
    workers.removeAllJobs(false, 0);
    workers.addJob([self = SafePointer<Waveform>(this), sample = source, serial, width, height, scale] {
        auto mono = sample->previewMono();
        if (mono.getNumSamples() == 0) {
            return;
        }
        auto trace = WaveformImage::live(Buffer<float>(mono, 0), width, height, true);
        auto backing = WaveformImage::shadow(trace, scale);
        Path contour;
        for (const auto& point : sample->periods) {
            const float note = 69.f + 12.f * std::log2((float) sample->rate / (440.f * point.length));
            const float x = point.frame / (float) sample->frames;
            const float y = jlimit(0.f, 1.f, .5f - (note - sample->pitch));
            if (&point == &sample->periods.front()) {
                contour.startNewSubPath(x, y);
            } else {
                contour.lineTo(x, y);
            }
        }
        MessageManager::callAsync([self, serial, trace, backing, contour = std::move(contour)] {
            if (self && self->revision == serial) {
                self->image = trace;
                self->shadow = backing;
                self->pitch = contour;
                self->repaint();
            }
        });
    });
}

namespace {

// The sample has no fixed note-off. Leave room to see a held note when
// the attack, decay and release together outlast the playable region.
struct EnvelopePlot {
    EnvelopePlot(const Zone* zone, const ADSR::Parameters& parameters) :
            duration(zone && zone->sample->frames ? (zone->end - zone->start) / zone->sample->rate : 1.)
        ,   hold(jmax(.2 * duration, duration - parameters.attack - parameters.decay - parameters.release))
        ,   span(parameters.attack + parameters.decay + hold + parameters.release)
        ,   shape(parameters) {}

    void draw(Graphics& g, Rectangle<float> area, double seconds, Colour ink) const {
        const float base = area.getBottom();
        const float peak = area.getY();
        const float level = base - shape.sustain * area.getHeight();
        const auto x = [&](double time) { return area.getX() + (float) (area.getWidth() * time / seconds); };
        const double decayEnd = shape.attack + shape.decay;
        Path curve;
        curve.startNewSubPath(area.getX(), base);
        curve.lineTo(x(shape.attack), peak);
        curve.lineTo(x(decayEnd), level);
        curve.lineTo(x(decayEnd + hold), level);
        curve.lineTo(x(span), base);
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(area.expanded(0.f, 3.f).getSmallestIntegerContainer());
        g.setColour(Colours::black.withAlpha(.25f));
        g.strokePath(curve, PathStrokeType(3.5f, PathStrokeType::curved));
        const PathStrokeType stroke(1.8f, PathStrokeType::curved);
        if (seconds > duration) {
            // Show the full setting, but dim the portion beyond the sample.
            g.setColour(ink.withAlpha(.4f));
            g.strokePath(curve, stroke);
            g.reduceClipRegion(area.withRight(x(duration)).expanded(0.f, 3.f).getSmallestIntegerContainer());
        }
        g.setColour(ink);
        g.strokePath(curve, stroke);
        for (const auto point : { Point<float>(x(shape.attack), peak), Point<float>(x(decayEnd), level),
                Point<float>(x(decayEnd + hold), level) }) {
            g.fillEllipse(point.x - 2.5f, point.y - 2.5f, 5.f, 5.f);
        }
    }

    double duration, hold, span;
    ADSR::Parameters shape;
};

}

void Waveform::paintEnvelope(Graphics& g, Rectangle<float> area) const {
    g.setColour(theme.canvasBackground);
    g.fillRoundedRectangle(area, 4.f);
    const EnvelopePlot preview(zone, synth.amplitudeEnvelope());
    const auto plot = area.reduced(8.f, 10.f);
    const float width = plot.getWidth() * (float) (preview.duration / preview.span);
    g.setColour(theme.border.withAlpha(.55f));
    g.drawHorizontalLine(roundToInt(plot.getCentreY()), plot.getX(), plot.getRight());
    if (source && source->overview.isValid()) {
        const auto& mask = source->overview;
        const double pixels = mask.getWidth() / (double) source->frames;
        const int first = (int) (zone->start * pixels);
        const int last = jmax(first + 1, roundToInt(zone->end * pixels));
        g.setColour(theme.periwinkle.withAlpha(.8f));
        g.drawImage(mask, roundToInt(plot.getX()), roundToInt(plot.getY()), jmax(1, roundToInt(width)),
                roundToInt(plot.getHeight()), first, 0, last - first, mask.getHeight(), true);
        if (plot.getWidth() - width > 1.f) {
            g.setColour(theme.border);
            g.drawVerticalLine(roundToInt(plot.getX() + width), plot.getY(), plot.getBottom());
        }
    }
    preview.draw(g, plot, preview.span, theme.master);
}

void Waveform::showEnvelope(bool show) {
    overlay = show;
    repaint();
}

void Waveform::paint(Graphics& g) {
    g.fillAll(theme.canvasBackground);
    if (!source || !source->frames) {
        g.setColour(theme.mutedText);
        g.setFont(theme.boldFont(18.f));
        g.drawText(source ? "Sample unavailable" : "Drop samples or a folder here",
                getLocalBounds(), Justification::centred);
        return;
    }
    auto body = getLocalBounds().toFloat();
    const auto ruler = body.removeFromTop(23.f);
    auto lane = body.removeFromBottom(56.f);
    const auto plot = plotArea();
    const double interval = source->frames / (8. * source->rate);
    g.setFont(FontOptions(13.f));
    for (int i = 0; i < 8; ++i) {
        const float x = plot.getX() + plot.getWidth() * i / 8.f;
        g.setColour(theme.border.withAlpha(.45f));
        g.drawVerticalLine(roundToInt(x), body.getY(), lane.getBottom());
        g.setColour(theme.mutedText);
        g.drawText(timeLabel(interval * i, interval),
                ruler.withX(x + 3.f).withWidth(plot.getWidth() / 8.f), Justification::centredLeft);
    }
    g.setColour(theme.border);
    g.drawHorizontalLine(roundToInt(body.getCentreY()), 0, body.getRight());
    g.drawHorizontalLine(roundToInt(lane.getY()), 0, body.getRight());
    g.drawHorizontalLine(roundToInt(lane.getCentreY()), 0, body.getRight());
    if (image.isValid()) {
        g.drawImage(shadow, body, RectanglePlacement::stretchToFit);
        g.drawImage(image, plot, RectanglePlacement::stretchToFit);
    } else if (source->overview.isValid()) {
        g.setColour(theme.periwinkle);
        g.drawImage(source->overview, plot, RectanglePlacement::stretchToFit, true);
    }
    const float a = xAt(zone->start);
    const float b = xAt(zone->end);
    g.setColour(theme.divider.withAlpha(.62f));
    g.fillRect(body.withRight(a));
    g.fillRect(body.withLeft(b));
    if (overlay) {
        const EnvelopePlot preview(zone, synth.amplitudeEnvelope());
        preview.draw(g, body.withLeft(a).withRight(b).reduced(0.f, 10.f), preview.duration, theme.master);
    }
    for (auto handle : { Handle::Start, Handle::End }) {
        const float x = handle == Handle::Start ? a : b;
        const bool active = handle == hovered;
        g.setColour(active ? theme.text : theme.copper);
        g.fillRect(x, body.getY(), active ? 2.f : 1.f, body.getHeight());
        g.fillRect(handle == Handle::Start ? x : x - 9.f, body.getY(), 9.f, 10.f);
    }
    if (cursor >= 0.f) {
        g.setColour(theme.text);
        g.drawVerticalLine(roundToInt(plot.getX() + plot.getWidth() * cursor), body.getY(), body.getBottom());
    }
    g.setColour(theme.periwinkle);
    g.strokePath(pitch, PathStrokeType(1.6f), AffineTransform::scale(plot.getWidth(), 42.f)
            .translated(plot.getX(), lane.getY() + 7.f));
    const auto label = lane.removeFromLeft(122.f).reduced(0, 2);
    g.setColour(theme.canvasBackground);
    g.fillRect(label);
    g.setColour(theme.periwinkle);
    const int root = roundToInt(source->pitch);
    const int cents = roundToInt((source->pitch - root) * 100);
    const auto text = root < 0 ? String("Unpitched") : noteName(root) + "  " + (cents > 0 ? "+" : "") + centText(cents);
    g.drawText(text, label, Justification::centred);
}

Waveform::Handle Waveform::handleAt(Point<float> point) const {
    if (!zone || !source->frames || !plotArea().expanded(8.f, 0.f).contains(point)) {
        return Handle::None;
    }
    const float left = std::abs(point.x - xAt(zone->start));
    const float right = std::abs(point.x - xAt(zone->end));
    const float radius = point.y < plotArea().getY() + 10.f ? 10.f : 6.f;
    if (jmin(left, right) > radius) {
        return Handle::None;
    }
    return left <= right ? Handle::Start : Handle::End;
}

void Waveform::hover(Handle handle) {
    if (hovered != handle) {
        hovered = handle;
        setMouseCursor(handle == Handle::None ? MouseCursor::NormalCursor : MouseCursor::LeftRightResizeCursor);
        repaint();
    }
}

void Waveform::mouseMove(const MouseEvent& e) {
    hover(handleAt(e.position));
}

void Waveform::mouseExit(const MouseEvent&) {
    if (dragging == Handle::None) {
        hover(Handle::None);
    }
}

void Waveform::mouseDown(const MouseEvent& e) {
    if (!zone || !source->frames || !e.mods.isLeftButtonDown()) {
        return;
    }
    dragging = handleAt(e.position);
    hover(dragging);
    if (dragging != Handle::None) {
        original = dragging == Handle::Start ? zone->start : zone->end;
    } else if (plotArea().contains(e.position)) {
        const float fraction = (e.position.x - plotArea().getX()) / plotArea().getWidth();
        listen(jlimit(zone->start, zone->end - 1, roundToInt(fraction * source->frames)));
    }
}

void Waveform::mouseDrag(const MouseEvent& e) {
    if (dragging != Handle::None) {
        const int frame = original + roundToInt(e.getDistanceFromDragStartX() * (double) source->frames
                / plotArea().getWidth());
        if (dragging == Handle::Start) {
            zone->start = jlimit(0, zone->end - 1, frame);
        } else {
            zone->end = jlimit(zone->start + 1, source->frames, frame);
        }
        trimMoved();
        repaint();
    }
}

void Waveform::mouseUp(const MouseEvent& e) {
    const auto handle = dragging;
    dragging = Handle::None;
    hover(handleAt(e.position));
    if (handle != Handle::None && original != (handle == Handle::Start ? zone->start : zone->end)) {
        changed();
    }
}

}
