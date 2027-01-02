#include <cmath>

#include "UI/PanelPlaybackOverlay.h"
#include "Nodes/Envelope/Rendering/EnvelopeSectionColours.h"

namespace CycleV2 {

bool PanelPlaybackOverlay::setFrame(const PlaybackCursorFrame& next) {
    bool changed = frame.nodeKey != next.nodeKey || frame.count != next.count;
    for (size_t index = 0; !changed && index < next.count; ++index) {
        const auto& previous = frame.voices[index];
        const auto& current = next.voices[index];
        changed = previous.morph != current.morph || previous.envelopeTime != current.envelopeTime
                || previous.hasMorph != current.hasMorph
                || previous.hasEnvelopeTime != current.hasEnvelopeTime
                || previous.released != current.released;
    }
    if (changed) {
        frame = next;
    }
    return changed;
}

bool PanelPlaybackOverlay::setSlice(float position) {
    if (slice == position) {
        return false;
    }
    slice = position;
    return true;
}

bool PanelPlaybackOverlay::setKeyScaleAxis(int axis) {
    if (keyScaleAxis == axis) {
        return false;
    }
    keyScaleAxis = axis;
    return true;
}

std::array<PanelPlaybackOverlay::Line, 2 * PlaybackCursorFrame::capacity>
PanelPlaybackOverlay::lines(int axis, bool envelope, bool surface, size_t& count) const {
    std::array<Line, 2 * PlaybackCursorFrame::capacity> result;
    count = 0;
    const size_t morphIndex = axis == Vertex::Red ? 1 : axis == Vertex::Blue ? 2 : 0;
    for (size_t index = 0; index < frame.count; ++index) {
        const auto& voice = frame.voices[index];
        if (envelope && !surface && voice.hasEnvelopeTime) {
            result[count++] = { voice.envelopeTime, false, voice.released };
        }
        if (surface && voice.hasMorph) {
            result[count++] = { voice.morph[morphIndex], envelope, voice.released };
        }
    }
    if (surface && frame.count == 0) {
        result[count++] = { slice, envelope };
    }
    return result;
}

std::array<PanelPlaybackOverlay::Marker, PlaybackCursorFrame::capacity>
PanelPlaybackOverlay::dots(int axis, bool envelope, size_t& count) const {
    std::array<Marker, PlaybackCursorFrame::capacity> result;
    count = 0;
    const size_t morphIndex = axis == Vertex::Red ? 1 : axis == Vertex::Blue ? 2 : 0;
    for (size_t index = 0; index < frame.count; ++index) {
        const auto& voice = frame.voices[index];
        if (voice.hasMorph && (envelope ? voice.hasEnvelopeTime : axis == keyScaleAxis)) {
            result[count++] = { envelope ? Point<float>(voice.envelopeTime, voice.morph[morphIndex])
                    : Point<float>(voice.morph[morphIndex], 0.f), voice.released };
        }
    }
    return result;
}

void PanelPlaybackOverlay::draw(Panel& panel, int axis, bool envelope, bool surface) const {
    auto* renderer = panel.getPanelRenderer();
    if (renderer == nullptr) {
        return;
    }
    size_t count {};
    const auto cursors = lines(axis, envelope, surface, count);
    for (size_t index = 0; index < count; ++index) {
        const auto& line = cursors[index];
        const float coordinate = line.horizontal ? panel.sy(line.position) : panel.sx(line.position);
        const float limit = (float) (line.horizontal ? panel.getHeight() : panel.getWidth());
        if (coordinate < 0.f || coordinate > limit || limit < 1.f) {
            continue;
        }
        const auto colour = playbackCursorColour(line.released);
        if (!surface) {
            renderer->setCurrentLineWidth(1.f);
            renderer->setCurrentColour(colour.withAlpha(0.85f));
            renderer->drawLine(coordinate, 0.f, coordinate, (float) panel.getHeight(), false);
            continue;
        }

        // Filled strips keep a solid centre even when GL scales thin lines for the display.
        const float start = jmin(std::floor(coordinate), limit - 1.f);
        const auto drawStrip = [&](float border, const Color& tint) {
            renderer->setCurrentColour(tint);
            const float low = start - border;
            const float high = start + 1.f + border;
            if (line.horizontal) {
                renderer->fillRect(0.f, low, (float) panel.getWidth(), high, false);
            } else {
                renderer->fillRect(low, 0.f, high, (float) panel.getHeight(), false);
            }
        };
        drawStrip(1.f, Color(0.04f, 0.06f, 0.09f, 0.76f));
        drawStrip(0.f, colour.withAlpha(1.f));
    }
    if (surface) {
        const auto markers = dots(axis, envelope, count);
        renderer->enableSmoothing();
        for (size_t index = 0; index < count; ++index) {
            const Vertex2 point(panel.sx(markers[index].position.x),
                    envelope ? panel.sy(markers[index].position.y) : (float) panel.getHeight() - 8.f);
            if (point.x >= 0.f && point.x <= panel.getWidth()
                    && point.y >= 0.f && point.y <= panel.getHeight()) {
                float x[] { point.x - 4.f, point.x, point.x + 4.f, point.x, point.x - 4.f };
                float y[] { point.y, point.y - 4.f, point.y, point.y + 4.f, point.y };
                BufferXY diamond { { x, 5 }, { y, 5 } };
                renderer->setCurrentLineWidth(4.f);
                renderer->setCurrentColour(0.04f, 0.06f, 0.09f, 0.95f);
                renderer->drawLineStrip(diamond, false);
                renderer->setCurrentLineWidth(2.f);
                renderer->setCurrentColour(playbackCursorColour(markers[index].released));
                renderer->drawLineStrip(diamond, false);
            }
        }
    }
}

void PanelPlaybackOverlay::appendAutomation(DynamicObject& state,
        int axis, bool envelope, bool surface) const {
    size_t count {};
    const auto cursors = lines(axis, envelope, surface, count);
    Array<var> values;
    for (size_t index = 0; index < count; ++index) {
        auto* cursor = new DynamicObject();
        cursor->setProperty("position", cursors[index].position);
        cursor->setProperty("released", cursors[index].released);
        cursor->setProperty("axis", cursors[index].horizontal ? "y" : "x");
        values.add(cursor);
    }
    state.setProperty("playbackCursors", values);
    state.setProperty("playbackVoiceCount", (int) frame.count);
    Array<var> positions;
    if (surface) {
        const auto markers = dots(axis, envelope, count);
        for (size_t index = 0; index < count; ++index) {
            auto* marker = new DynamicObject();
            marker->setProperty("released", markers[index].released);
            marker->setProperty("x", markers[index].position.x);
            marker->setProperty("y", markers[index].position.y);
            positions.add(marker);
        }
    }
    state.setProperty("playbackDots", positions);
    state.setProperty("playbackMarkerAnchor", envelope ? "surface" : "primaryAxis");
}

}
