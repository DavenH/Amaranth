#include "UI/SpectrumLane.h"
#include "UI/Workspace.h"
#include "Midi/PlaybackCursor.h"

namespace Daw {

using namespace juce;

SpectrumLane::SpectrumLane(Engine& engine, const String& track, double bpm) :
        source  (engine.weak_from_this())
    ,   id      (track)
    ,   rate    (engine.sampleRate())
    ,   tempo   (bpm)
    ,   input   (std::make_shared<Amaranth::StftInput>())
    ,   history (stream, rate, {})
    ,   waveform(stream, id == "master" ? 47 : 72) {
    engine.monitorSpectrum(id, input);
}

SpectrumLane::~SpectrumLane() {
    if (auto engine = source.lock()) {
        engine->monitorSpectrum(id, nullptr);
    }
}

bool SpectrumLane::matches(Engine& engine, double bpm) const {
    return source.lock().get() == &engine && rate == engine.sampleRate() && tempo == bpm;
}

void SpectrumLane::update(OutputClock::Position position) {
    stream.drain(*input, [this](int64 end, Buffer<float> power, bool) {
        history.write(end, power, stream.revision(), stream.pass());
        waveform.write(end, stream);
    });
    const auto sample = std::llround(position.beat * rate * 60. / tempo);
    history.present(position.firstPass, position.pass, sample);
    waveform.present(position.firstPass, position.pass, sample);
    if (auto engine = source.lock()) {
        const auto revision = engine->channelRevision(id);
        history.setCurrentRevision(revision);
        waveform.setCurrentRevision(revision);
    }
}

void SpectrumLane::setView(SignalMode mode, bool light) {
    Amaranth::SignalHistory* next = &history;
    if (mode == SignalMode::Waveform) {
        next = &waveform;
    }
    if (next != display) {
        releaseImage();
        display = next;
    }
    display->setLightBackground(light);
}

void SpectrumLane::paint(Graphics& g, Rectangle<int> area, double firstBeat, double span) {
    pixelScale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& raster = image(firstBeat, span / area.getWidth(), area.getWidth());
    g.setOpacity(1.f);
    g.drawImage(raster, area.toFloat(), RectanglePlacement::stretchToFit);
}

const Image& SpectrumLane::image(double firstBeat, double beatsPerPixel, int width) {
    // A pan or zoom can repaint between transport ticks.
    rasterize(firstBeat, beatsPerPixel, width);
    return display->image();
}

RectangleList<int> SpectrumLane::rasterize(double firstBeat, double beatsPerPixel, int width) {
    if (width <= 0) {
        return {};
    }
    const double samplesPerBeat = rate * 60. / tempo;
    const int pixels = display == &history ? width : jmax(1, roundToInt(width * pixelScale));
    const double scale = (double) pixels / width;
    auto dirty = display->update(firstBeat * samplesPerBeat, beatsPerPixel * samplesPerBeat / scale, pixels);
    if (width == pixels) {
        return dirty;
    }
    RectangleList<int> logical;
    for (auto rect : dirty) {
        const int left = (int) std::floor(rect.getX() / scale);
        const int right = (int) std::ceil(rect.getRight() / scale);
        logical.add(rect.withX(left).withWidth(right - left));
    }
    return logical;
}

SignalSelector Workspace::masterSelector() const {
    return { masterLane.withWidth(trackInfoWidth), true };
}

SignalMode Workspace::signalMode(const String& id) const {
    const auto it = signals.find(id);
    return it == signals.end() ? SignalMode::Off : it->second.mode;
}

void Workspace::selectSignal(int index, SignalMode mode) {
    const String id = index < 0 ? String("master") : rows[index].track["id"].toString();
    const auto previous = signalMode(id);
    if (previous == mode) {
        return;
    }
    if (mode == SignalMode::Off) {
        signals.erase(id);
    } else {
        auto& lane = signals[id];
        lane.index = index;
        lane.mode = mode;
    }
    if (index >= 0 && (previous == SignalMode::Off || mode == SignalMode::Off)) {
        resized();
    } else {
        repaint(index < 0 ? masterLane : trackBounds(index));
    }
    updateSignals();
}

void Workspace::paintMaster(Graphics& g) {
    auto area = masterLane.withTrimmedLeft(laneStart());
    const auto controls = masterLane.withWidth(laneStart());
    if (g.clipRegionIntersects(controls)) {
        g.setColour(palette.surface.interpolatedWith(palette.master, 0.25f));
        g.fillRect(controls);
        paintTexture(g, controls);
        g.setColour(palette.master);
        g.fillRect(masterLane.withWidth(5));
        g.setFont(FontOptions(14.f, Font::bold));
        g.drawText("Master", controls.withTrimmedLeft(11), Justification::centredLeft);
        masterSelector().paint(g, palette, signalMode("master"), controlHover, palette.master);
        if (!strips.empty() && g.clipRegionIntersects(strips.back().bounds)) {
            paintStrip(g, strips.back());
        }
    }
    Graphics::ScopedSaveState save(g);
    if (!g.reduceClipRegion(area)) {
        return;
    }
    g.setColour(palette.mesa ? palette.surface : Colour(0xff111822));
    g.fillRect(area);
    if (auto it = signals.find("master"); it != signals.end() && it->second.view) {
        it->second.view->paint(g, area.withTrimmedBottom(1), firstBeat, span);
    }
    g.setColour(palette.mesa ? palette.text : Colours::white);
    Amaranth::PlaybackCursor::paint(g, playheadX(displayPosition.beat), (float) area.getY(), (float) area.getBottom(), 0.f);
}

void Workspace::updateSignals() {
    if (signals.empty()) {
        return;
    }
    auto& engine = session.audio();
    const double bpm = session.project()["tempo"];
    for (auto& [id, lane] : signals) {
        if (lane.view && !lane.view->matches(engine, bpm)) {
            lane.view.reset();
        }
        if (!lane.view) {
            lane.view = std::make_shared<SpectrumLane>(engine, id, bpm);
        }
        lane.view->update(displayPosition);
        const bool master = id == "master";
        lane.view->setView(lane.mode, palette.mesa);
        const auto area = master ? masterLane.withTrimmedLeft(laneStart()) : signalBounds(lane.index);
        if (area.isEmpty() || (!master && (lane.index < firstRow || !area.intersects(timeline)))) {
            lane.view->releaseImage();
            continue;
        }
        const auto dirty = lane.view->rasterize(firstBeat, span / area.getWidth(), area.getWidth());
        for (auto rect : dirty) {
            const auto columns = rect.translated(area.getX(), area.getY());
            repaint(master ? columns.withHeight(area.getHeight()) : timeline.getIntersection(columns));
        }
    }
}

}
