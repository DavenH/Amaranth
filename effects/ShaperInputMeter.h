#pragma once

#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/CanvasChromeMetrics.h>

#include "DistortionModel.h"

namespace Effects {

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
        auto bounds = getLocalBounds();
        g.setColour(Colour(0xffa3afbc));
        g.setFont(FontOptions(12.f));
        g.drawText("Input peaks", bounds.withTrimmedRight(146), Justification::centredRight);
        const auto bar = bounds.removeFromRight(120).withHeight(5).withY(getHeight() / 2 - 8);
        drawPeak(g, bar, positive, "+", Colour(0xffffc385));
        drawPeak(g, bar.translated(0, 12), negative, "-", Colour(0xff9ccaff));
    }

private:
    static void drawPeak(Graphics& g, Rectangle<int> bar, float magnitude, String sign, Colour ink) {
        g.setColour(ink);
        g.drawText(sign, bar.withX(bar.getX() - 16).withWidth(10).expanded(0, 5), Justification::centred);
        g.setColour(Colour(0xff35404b));
        g.fillRect(bar);
        auto lit = bar.removeFromLeft(roundToInt(jmin(1.f, magnitude) * bar.getWidth()));
        g.setColour(Colour(0xff27313b).interpolatedWith(ink, 0.68f));
        g.fillRect(lit);
        g.setColour(ink);
        g.fillRect(lit.removeFromRight(2));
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
