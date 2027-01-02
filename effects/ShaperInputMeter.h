#pragma once

#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/CanvasChromeMetrics.h>

#include "DistortionModel.h"

namespace Effects {

// The editor shows the positive half of a mirrored transfer. Both polarities
// use the same horizontal distance from zero, even when one exceeds the table.
class ShaperInputMeter final : public Component, private Timer {
public:
    explicit ShaperInputMeter(ShaperPeaks& source) : peaks(source) {
        setInterceptsMouseClicks(false, false);
        setComponentID("shaperInput");
        startTimerHz(24);
    }

    ~ShaperInputMeter() override {
        peaks.watching = false;
        peaks.clear();
    }

    void visibilityChanged() override { updateVisibility(); }

    void paint(Graphics& g) override {
        const auto area = Plot::axes(getLocalBounds().toFloat().withTrimmedTop(stageHeaderHeight), 32);
        auto legend = getLocalBounds().removeFromTop(stageHeaderHeight).withTrimmedRight(16);
        auto readings = legend.removeFromRight(132);
        g.setFont(FontOptions(Amaranth::Properties::CanvasChromeMetrics::labelFontSize));
        drawPeak(g, area, readings.removeFromLeft(66), positive, false);
        drawPeak(g, area, readings.removeFromLeft(66), negative, true);
        g.setColour(Amaranth::CanvasChromePalette::navigationAccent);
        g.drawText("Input peaks", legend.withTrimmedRight(10), Justification::centredRight);
    }

private:
    static void drawPeak(Graphics& g, Rectangle<float> area, Rectangle<int> reading, float magnitude, bool negative) {
        const auto colour = negative ? Colour(0xff9ccaff) : Colour(0xffffc385);
        const String sign = negative ? "-" : "+";
        g.setColour(colour);
        const float x = area.getX() + area.getWidth() * jmin(1.f, magnitude);
        const auto line = [&](Line<float> segment) {
            constexpr float pattern[] { 4, 3 };
            if (negative) {
                g.drawDashedLine(segment, pattern, 2, 1.5f);
            } else {
                g.drawLine(segment, 1.5f);
            }
        };
        const float y = reading.getCentreY();
        line({ (float) reading.getX(), y, reading.getX() + 18.f, y });
        const String text = magnitude < 0.005f ? String("0.00") : sign + String(magnitude, 2);
        g.drawText(text, reading.withTrimmedLeft(22), Justification::centredLeft);
        if (magnitude < 0.001f) {
            return;
        }
        line({ x, area.getBottom(), x, area.getY() });
        const float edge = negative ? area.getBottom() : area.getY();
        const float tip = edge + (negative ? -7.f : 7.f);
        Path triangle;
        triangle.addTriangle(x - 4, edge, x + 4, edge, x, tip);
        g.fillPath(triangle);
    }

    bool updateVisibility() {
        const bool visible = isShowing();
        if (peaks.watching.exchange(visible, std::memory_order_relaxed) && !visible) {
            positive = negative = 0;
            peaks.clear();
        }
        return visible;
    }

    void timerCallback() override {
        if (!updateVisibility()) {
            return;
        }
        const auto read = [](std::atomic<float>& peak, float previous) {
            const auto next = jmax(previous * 0.83f, peak.exchange(0.f));
            return next < 0.001f ? 0.f : next;
        };
        const float up = read(peaks.positive, positive);
        const float down = read(peaks.negative, negative);
        if (positive != up || negative != down) {
            positive = up;
            negative = down;
            repaint();
        }
    }

    ShaperPeaks& peaks;
    float positive {};
    float negative {};
};

}
