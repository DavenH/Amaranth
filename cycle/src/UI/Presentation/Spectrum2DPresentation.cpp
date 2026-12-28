#include <algorithm>
#include <cmath>
#include <utility>

#include <Util/Arithmetic.h>
#include <Util/NumberUtils.h>

#include "Spectrum2DPresentation.h"

namespace Spectrum2DPresentation {
namespace {

CurveViewportPresentation::Layers outline(const ViewportGeometry::Bounds& bounds,
                                          const ZoomRect& zoom, const ViewportGeometry::GridSpec&) {
    CurveViewportPresentation::Layers result;
    result.foreground = ViewportPresentation::projectOutline(bounds, zoom);
    return result;
}

Buffer<float> view(const std::vector<float>& values) {
    return { const_cast<float*>(values.data()), int(values.size()) };
}

Line line(float x1, float y1, float x2, float y2, const Color& colour) {
    return { x1, y1, x2, y2, colour, colour };
}

void appendLabel(Frame& frame, const ScaleAtlas& atlas, size_t index, float x, float y) {
    const auto& scale = atlas.scales[index];
    const auto& rect = scale.atlasBounds;
    const auto clip = rect.getIntersection({ 0, 0, float(scaleAtlasWidth), float(scaleAtlasHeight) })
            .translated(x - rect.getX(), y - rect.getY());
    frame.labels.push_back({ index, scale.text, { x, y, rect.getWidth(), rect.getHeight() }, clip, rect,
            { x + 1, y + int(rect.getHeight()) }, { x + 2, y + int(rect.getHeight()) + 1 },
            Color(atlas.brightness), Color(0.04f) });
}

}

CurveViewportPresentation viewport(float spectralMargin) {
    CurveViewportPresentation result;
    result.title = magnitudeTitle;
    result.nameCorner = { -8.f, 5.f };
    result.paddingLeft = ViewportPresentation::defaultPanelPadding;
    result.initialZoom.w = 0.95f;
    result.initialZoom.x = 0.05f;
    result.initialZoom.xMinimum = -spectralMargin;
    result.initialZoom.xMaximum = 1 + spectralMargin;
    result.zoomAnchors.top = false;
    result.layers = outline;
    return result;
}

std::vector<float> decibelLevels(float amplitudeTension) {
    std::vector<float> result(decibelScaleCount);
    // Powers of one half are exact; retain the original double recurrence before mapping.
    double value = 1;
    for (auto& level : result) {
        level = float(value *= 0.5);
    }
    Arithmetic::applyLogMapping(view(result), amplitudeTension);
    return result;
}

ScaleAtlas scaleAtlas(const Prepared& prepared, const State& state, const MeasureText& measure) {
    ScaleAtlas result;
    result.brightness = state.pointSizeScale == 1 ? 0.45f : 0.78f;
    const auto append = [&](const juce::String& text) {
        const auto extent = measure(text);
        const int position = result.scales.empty() ? 0 : int(result.scales.back().atlasBounds.getRight()) + 2;
        const int width = int(extent.advance + 1);
        result.scales.push_back({ text, { float(position), 0, float(width), extent.height },
                { float(position + 1), float(int(extent.height)) } });
    };
    for (const auto level : decibelLevels(prepared.amplitudeTension)) {
        const float amplitude = 2 * Arithmetic::invLogMapping(
                prepared.amplitudeTension * juce::MathConstants<float>::twoPi, level);
        append(juce::String(juce::roundToInt(NumberUtils::toDecibels(amplitude))));
    }
    if (prepared.currentMidiKey >= 0) {
        for (int index = 1; index < int(prepared.currentHarmonicRamp.size()) / 2; index *= 2) {
            const int value = index * 2;
            append(value > 1000 ? juce::String(value / 1000) + "k" : juce::String(value));
        }
    }
    return result;
}

Frame Builder::project(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                       const ZoomRect& zoom, const ScaleAtlas& atlas, const State& state) {
    Frame result;
    result.bounds = bounds;
    if (bounds.width <= 0 || bounds.height <= 0 || !ViewportGeometry::isValidZoom(zoom)) {
        return result;
    }
    result.threshold = line(ViewportGeometry::scaleX(0, bounds, zoom), ViewportGeometry::scaleY(0.5f, bounds, zoom),
            ViewportGeometry::scaleX(1, bounds, zoom), ViewportGeometry::scaleY(0.5f, bounds, zoom), Color(0.15f));
    if (levels.empty() || levelTension != prepared.amplitudeTension) {
        const auto decibels = decibelLevels(prepared.amplitudeTension);
        levels.ensureSize(int(decibels.size()));
        view(decibels).copyTo(levels.withSize(int(decibels.size())));
        levelTension = prepared.amplitudeTension;
    }
    if (!prepared.harmonicRamp.empty()) {
        background(prepared, bounds, zoom, result);
        partials(prepared, bounds, zoom, state, result);
    }
    labels(prepared, bounds, zoom, atlas, state, result);
    return result;
}

void Builder::background(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                          const ZoomRect& zoom, Frame& frame) {
    const int count = int(prepared.harmonicRamp.size());
    scaledRamp.ensureSize(count);
    auto ramp = scaledRamp.withSize(count);
    view(prepared.harmonicRamp).copyTo(ramp);
    ViewportGeometry::scaleX(ramp, bounds, zoom);
    frame.work.harmonicValuesProjected += count;
    frame.background.emplace_back(Fill { 0, 0, float(bounds.width), float(bounds.height), Color(0.065f), Color(0.065f) });
    const auto limits = prepared.frequencyLimits;
    if (limits.getStart() < 0) {
        frame.background.emplace_back(Fill { ViewportGeometry::scaleX(limits.getStart(), bounds, zoom), 0,
                ViewportGeometry::scaleX(0, bounds, zoom), float(bounds.height), Color(0.1f), Color(0.1f) });
    }
    if (limits.getEnd() > 1) {
        frame.background.emplace_back(Fill { ViewportGeometry::scaleX(1, bounds, zoom), 0,
                ViewportGeometry::scaleX(limits.getEnd(), bounds, zoom), float(bounds.height), Color(0.1f), Color(0.1f) });
    }
    if (prepared.magnitude) {
        magnitudeGrid(count, bounds, zoom, frame);
    } else {
        phaseGrid(prepared, bounds, zoom, frame);
    }
}

void Builder::magnitudeGrid(int harmonicCount, const ViewportGeometry::Bounds& bounds,
                            const ZoomRect& zoom, Frame& frame) {
    progress.ensureSize(juce::jmax(harmonicCount, levels.size()));
    auto harmonicProgress = progress.withSize(harmonicCount);
    harmonicProgress.ramp(0.f, 1 / float(harmonicProgress.size()));
    const float y0 = ViewportGeometry::scaleY(0, bounds, zoom);
    const float y1 = ViewportGeometry::scaleY(1, bounds, zoom);
    for (int index = 0; index < harmonicProgress.size() - 7; index += 4) {
        const float base = index % 16 == 0 ? 0.165f : 0.14f;
        frame.background.emplace_back(Line { scaledRamp[index], y0, scaledRamp[index], y1,
                Color(base - 0.08f * harmonicProgress[index]), Color(0.07f - 0.01f * harmonicProgress[index]) });
    }
    phaseCopy.ensureSize(levels.size());
    auto scaledLevels = phaseCopy.withSize(levels.size());
    levels.copyTo(scaledLevels);
    ViewportGeometry::scaleY(scaledLevels, bounds, zoom);
    auto amounts = progress.withSize(levels.size());
    amounts.ramp(1.f, -1 / float(amounts.size()));
    const float x0 = ViewportGeometry::scaleX(0, bounds, zoom);
    const float x1 = ViewportGeometry::scaleX(1, bounds, zoom);
    for (int index = 0; index < amounts.size(); ++index) {
        frame.background.emplace_back(Line { x0, scaledLevels[index], x1, scaledLevels[index],
                Color(0.16f - 0.06f * amounts[index]), Color(0.07f - 0.005f * amounts[index]) });
    }
}

void Builder::phaseGrid(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                        const ZoomRect& zoom, Frame& frame) {
    const float powerScale = powf(2, -prepared.phaseScale * 0.5f);
    const int harmonicCount = int(prepared.harmonicRamp.size());
    const int count = harmonicCount / 4;
    if (count == 0) {
        return;
    }
    reducedRamp.ensureSize(count);
    phaseLines.ensureSize(count);
    phaseCopy.ensureSize(count);
    // The old destination retained a larger backing allocation. Restrict SampleDown
    // to its visible prefix so a remainder cannot write beyond this owning scratch.
    auto reduced = reducedRamp.withSize(count);
    auto phases = phaseLines.withSize(count);
    auto copy = phaseCopy.withSize(count);
    reduced.downsampleFrom(scaledRamp.withSize(count * 4), 4);
    const float y0 = ViewportGeometry::scaleY(0, bounds, zoom);
    const float y1 = ViewportGeometry::scaleY(1, bounds, zoom);
    for (const float x : reduced) {
        frame.background.emplace_back(line(x, y0, x, y1, Color(0.07f)));
    }
    phases.ramp(1.f, 1.f).sqrt().divCRev(0.5f).mul(powerScale).add(0.5f);
    int repetitions = int(1.f / powerScale) * 8;
    NumberUtils::constrain(repetitions, 8, harmonicCount);
    for (int index = 0; index < repetitions; ++index) {
        const Color colour(index % 8 == 7 ? 0.12f : 0.09f);
        for (int side = 0; side < 2; ++side) {
            if (side == 1) {
                phases.subCRev(1.f);
            }
            phases.copyTo(copy);
            ViewportGeometry::scaleY(copy, bounds, zoom);
            LineStrip strip;
            strip.colour = colour;
            strip.points.reserve(count);
            for (int point = 0; point < count; ++point) {
                strip.points.emplace_back(reduced[point], copy[point]);
            }
            frame.background.emplace_back(std::move(strip));
            frame.work.phaseValuesProjected += count;
        }
        phases.add(-0.5f).mul(float(index + 2) / float(index + 1)).add(0.5f);
    }
}

std::optional<Builder::Bars> Builder::prepareBars(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                                                 const ZoomRect& zoom, Work& work) {
    const int count = int(std::min(prepared.harmonicRamp.size(), prepared.column.size()));
    if (count < 2) {
        return std::nullopt;
    }
    scaledColumn.ensureSize(count);
    auto y = scaledColumn.withSize(count);
    view(prepared.column).withSize(count).copyTo(y);
    y.mul(0.995f);
    ViewportGeometry::scaleY(y, bounds, zoom);
    work.columnValuesProjected += count;
    // Background and partials shared the original X scratch but applied the same
    // Buffer transform separately. Retain that operation order on the visible prefix.
    auto x = scaledRamp.withSize(count);
    view(prepared.harmonicRamp).withSize(count).copyTo(x);
    ViewportGeometry::scaleX(x, bounds, zoom);
    work.harmonicValuesProjected += count;
    const auto ramp = view(prepared.harmonicRamp).withSize(count);
    int start = 0;
    while (start < count && ramp[start] < zoom.x) {
        ++start;
    }
    if (start > 0) {
        --start;
    }
    int end = count - 1;
    while (ramp[end] > zoom.w + zoom.x && end > 0) {
        --end;
    }
    end = juce::jmin(count - 1, end + 1);
    const auto transition = [&](int from, float width) {
        while (from > 1) {
            ++work.widthComparisons;
            if (x[from] - x[from - 1] >= width) {
                break;
            }
            --from;
        }
        return from;
    };
    const int one = transition(end, 2);
    if (one <= 2) {
        return std::nullopt;
    }
    const int three = transition(one, 4);
    const int six = transition(three, 7);
    const float base = ViewportGeometry::scaleY(prepared.magnitude ? 0.f : 0.5f, bounds, zoom);
    // The original highlight consulted the next harmonic in the full background
    // scratch even when the processed column ended earlier. Retain that value
    // through a valid full-ramp view rather than indexing outside the prefix.
    return Bars { scaledRamp.withSize(int(prepared.harmonicRamp.size())), y,
                  juce::jlimit(0, end, start), end, one, three, six, base };
}

void Builder::partials(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                       const ZoomRect& zoom, const State& state, Frame& frame) {
    if (const auto bars = prepareBars(prepared, bounds, zoom, frame.work)) {
        highlight(state, *bars, ViewportGeometry::scaleY(1, bounds, zoom), frame.beforeTail);
        barFills(*bars, frame);
        barOutlines(*bars, frame.afterTail);
    }
}

void Builder::highlight(const State& state, const Bars& bars, float top, Drawing& drawing) {
    const int harmonic = state.closestHarmonic;
    if (!state.mouseOver || harmonic < 0 || harmonic >= bars.y.size()) {
        return;
    }
    const auto x = bars.x;
    const auto y = bars.y;
    const float right = x[harmonic] + (x[juce::jmin(x.size() - 1, harmonic + 1)] - x[harmonic] - 2);
    drawing.emplace_back(Fill { x[harmonic], top, right, y[harmonic] - 1,
            Color(0.3f, 0.4f, 0.7f, 0.15f), Color(0.3f, 0.4f, 0.7f, 0.3f) });
    const Color highlightColour(0.3f, 0.4f, 0.8f, 0.5f);
    const float left = x[harmonic] + int(harmonic == 0);
    drawing.emplace_back(line(left, y[harmonic], left, bars.base, highlightColour));
    drawing.emplace_back(line(right, y[harmonic], right, bars.base, highlightColour));
}

void Builder::barFills(const Bars& bars, Frame& frame) {
    const auto x = bars.x;
    const auto y = bars.y;
    const Color light(0.6f, 0.6f, 0.65f, 0.35f);
    const Color dark = light.withAlpha(0.15f);
    int index = bars.start;
    for (; index < bars.six; ++index) {
        const float right = x[index] + ((x[index + 1] - x[index]) - 2);
        frame.beforeTail.emplace_back(Fill { x[index], y[index], right, bars.base, light, dark });
    }
    for (; index < bars.one; ++index) {
        const float left = x[index] - 1;
        const float right = left + (x[index + 1] - x[index]);
        frame.beforeTail.emplace_back(Fill { left, y[index], right, bars.base, light, dark });
    }
    frame.denseTail.baseY = bars.base;
    frame.denseTail.baseAlpha = 0.15f;
    for (; index <= bars.end; ++index) {
        frame.denseTail.positions.push_back({ x[index] - 1, y[index], light });
    }
}

void Builder::barOutlines(const Bars& bars, std::vector<Line>& drawing) {
    const auto x = bars.x;
    const auto y = bars.y;
    const Color outline(0.75f, 0.75f, 0.85f, 0.35f);
    progress.ensureSize(bars.three - bars.six);
    auto fade = progress.withSize(bars.three - bars.six);
    if (!fade.empty()) {
        fade.ramp(float(fade.size()), -1.f).div(float(fade.size())).sqr();
    }
    for (int index = bars.start; index < bars.three; ++index) {
        const Color colour = index < bars.six ? outline : outline.withAlpha(fade[index - bars.six] * 0.4f);
        const float top = int(y[index]) + 1;
        const float right = x[index] + ((x[index + 1] - x[index]) - 2);
        drawing.push_back(line(x[index], top, right, top, colour));
    }
    int index = bars.start;
    for (; index < bars.six; ++index) {
        const float top = int(y[index]) + 1;
        const float right = x[index] + (x[index + 1] - x[index] - 2);
        drawing.push_back(line(x[index], bars.base, x[index], top, outline));
        drawing.push_back(line(right, bars.base, right, top, outline));
    }
    for (; index < bars.three; ++index) {
        const float top = int(y[index]) + 1;
        const float right = x[index] + ((x[index + 1] - x[index]) - 1);
        const Color colour = outline.withAlpha(fade[index - bars.six] * 0.4f);
        drawing.push_back(line(x[index], top, x[index], bars.base, colour));
        drawing.push_back(line(right - 1, top, right - 1, bars.base, colour));
        drawing.push_back(line(right, bars.base, right,
                float(juce::jmin(int(top), int(y[index + 1]) + 1)), Color(0.1f).withAlpha(fade[index - bars.six])));
    }
}

void Builder::labels(const Prepared& prepared, const ViewportGeometry::Bounds& bounds,
                     const ZoomRect& zoom, const ScaleAtlas& atlas, const State& state, Frame& frame) {
    if (!prepared.magnitude || atlas.scales.size() < size_t(levels.size())) {
        return;
    }
    size_t index = 0;
    for (const float level : levels) {
        const auto& rect = atlas.scales[index].atlasBounds;
        const float y = ViewportGeometry::scaleY(level, bounds, zoom);
        if (y < bounds.height - 10) {
            appendLabel(frame, atlas, index, bounds.width - rect.getWidth() - 2, y);
        }
        ++index;
    }
    if (prepared.selectedMidiKey > 0) {
        const float top = 3 - state.pointSizeScale * 1.5f;
        for (int harmonic = 1; harmonic * 2 < int(prepared.harmonicRamp.size()) && index < atlas.scales.size(); harmonic *= 2) {
            const auto& rect = atlas.scales[index].atlasBounds;
            const float x = ViewportGeometry::scaleX(prepared.harmonicRamp[size_t(harmonic * 2)], bounds, zoom);
            appendLabel(frame, atlas, index, x - rect.getWidth() - 2, top);
            ++index;
        }
    }
}

}
