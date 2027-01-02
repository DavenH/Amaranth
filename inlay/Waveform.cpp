#include "Waveform.h"

#include "UI/WaveformImage.h"

namespace Inlay {

using namespace juce;
using Amaranth::WaveformImage;

void Waveform::setZone(Zone* next) {
    zone = next;
    auto sample = next ? next->sample : nullptr;
    if (source != sample) {
        dragging = false;
        source = sample;
        prepare();
    }
    repaint();
}

void Waveform::resized() {
    prepare();
}

void Waveform::prepare() {
    const int serial = ++revision;
    image = {};
    shadow = {};
    pitch.clear();
    const float scale = Component::getApproximateScaleFactorForComponent(this)
            * (getPeer() ? (float) getPeer()->getPlatformScaleFactor() : 1.f);
    const int width = roundToInt((getWidth() - 2 * WaveformImage::shadowMargin) * scale);
    const int height = roundToInt((getHeight() - 79) * scale);
    if (width <= 0 || height < 2 || !source || !source->audio.getNumSamples()) {
        return;
    }
    workers.removeAllJobs(false, 0);
    workers.addJob([self = SafePointer<Waveform>(this), sample = source, serial, width, height, scale] {
        const auto& data = sample->audio;
        AudioBuffer<float> mono(1, data.getNumSamples());
        mono.copyFrom(0, 0, data, 0, 0, data.getNumSamples());
        if (data.getNumChannels() == 2) {
            mono.addFrom(0, 0, data, 1, 0, data.getNumSamples());
        }
        const float peak = mono.getMagnitude(0, mono.getNumSamples());
        if (peak > 0.f) {
            mono.applyGain(1.f / peak);
        }
        auto trace = WaveformImage::live(Buffer<float>(mono, 0), width, height, true);
        auto backing = WaveformImage::shadow(trace, scale);
        Path contour;
        for (const auto& point : sample->periods) {
            const float note = 69.f + 12.f * std::log2((float) sample->rate / (440.f * point.length));
            const float x = point.frame / (float) data.getNumSamples();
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

void Waveform::paint(Graphics& g) {
    g.fillAll(theme.canvasBackground);
    if (!source || !source->audio.getNumSamples()) {
        g.setColour(theme.mutedText);
        g.setFont(theme.boldFont(18.f));
        g.drawText(source ? "Sample unavailable" : "Drop samples or a folder here",
                getLocalBounds(), Justification::centred);
        return;
    }
    auto body = getLocalBounds().toFloat();
    const auto ruler = body.removeFromTop(23.f);
    auto lane = body.removeFromBottom(56.f);
    const auto plot = body.reduced((float) WaveformImage::shadowMargin, 0.f);
    const float length = (float) source->audio.getNumSamples();
    g.setFont(FontOptions(13.f));
    for (int i = 0; i < 8; ++i) {
        const float x = plot.getX() + plot.getWidth() * i / 8.f;
        g.setColour(theme.border.withAlpha(.45f));
        g.drawVerticalLine(roundToInt(x), body.getY(), lane.getBottom());
        g.setColour(theme.mutedText);
        g.drawText(String(length * i / (8. * source->rate), 2) + " s",
                ruler.withX(x + 3.f).withWidth(plot.getWidth() / 8.f), Justification::centredLeft);
    }
    g.setColour(theme.border);
    g.drawHorizontalLine(roundToInt(body.getCentreY()), 0, body.getRight());
    g.drawHorizontalLine(roundToInt(lane.getY()), 0, body.getRight());
    g.drawHorizontalLine(roundToInt(lane.getCentreY()), 0, body.getRight());
    if (image.isValid()) {
        g.drawImage(shadow, body, RectanglePlacement::stretchToFit);
        g.drawImage(image, plot, RectanglePlacement::stretchToFit);
    }
    const float a = plot.getX() + plot.getWidth() * zone->start / length;
    const float b = plot.getX() + plot.getWidth() * zone->end / length;
    g.setColour(theme.divider.withAlpha(.62f));
    g.fillRect(body.withRight(a));
    g.fillRect(body.withLeft(b));
    g.setColour(theme.copper);
    for (float x : { a, b }) {
        g.drawVerticalLine(roundToInt(x), body.getY(), body.getBottom());
        g.fillRect(x == a ? x : x - 9.f, body.getY(), 9.f, 10.f);
    }
    if (cursor >= 0.f) {
        g.setColour(theme.text);
        g.drawVerticalLine(roundToInt(plot.getX() + plot.getWidth() * cursor), body.getY(), body.getBottom());
    }
    g.setColour(theme.periwinkle);
    g.strokePath(pitch, PathStrokeType(1.6f), AffineTransform::scale(plot.getWidth(), 42.f)
            .translated(plot.getX(), lane.getY() + 7.f));
    const auto label = lane.removeFromLeft(100.f).reduced(0, 2);
    g.setColour(theme.canvasBackground);
    g.fillRect(label);
    g.setColour(theme.periwinkle);
    const int root = roundToInt(source->pitch);
    const int cents = roundToInt((source->pitch - root) * 100);
    const auto text = root < 0 ? String("Unpitched") : noteName(root) + "  " + (cents > 0 ? "+" : "") + String(cents) + " ct";
    g.drawText(text, label, Justification::centred);
}

void Waveform::mouseDown(const MouseEvent& e) {
    if (!zone || !source->audio.getNumSamples()) {
        return;
    }
    const int margin = WaveformImage::shadowMargin;
    const float position = (e.position.x - margin) / (getWidth() - 2 * margin) * source->audio.getNumSamples();
    left = position < (zone->start + zone->end) * .5f;
    original = left ? zone->start : zone->end;
    dragging = true;
}

void Waveform::mouseDrag(const MouseEvent& e) {
    if (dragging) {
        const int frame = original + roundToInt(e.getDistanceFromDragStartX() * (double) source->audio.getNumSamples()
                / (getWidth() - 2 * WaveformImage::shadowMargin));
        if (left) {
            zone->start = jlimit(0, zone->end - 1, frame);
        } else {
            zone->end = jlimit(zone->start + 1, source->audio.getNumSamples(), frame);
        }
        repaint();
    }
}

void Waveform::mouseUp(const MouseEvent&) {
    if (dragging && original != (left ? zone->start : zone->end)) {
        changed();
    }
    dragging = false;
}

}
