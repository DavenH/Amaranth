#include "UI/SpectrumLane.h"
#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

SpectrumLane::SpectrumLane(Engine& engine, const String& track, double bpm) :
        source  (engine.weak_from_this())
    ,   id      (track)
    ,   rate    (engine.sampleRate())
    ,   tempo   (bpm)
    ,   history (stream, rate, {}) {}

SpectrumLane::~SpectrumLane() {
    suspend();
}

void SpectrumLane::suspend() {
    if (!input) {
        return;
    }
    if (auto engine = source.lock()) {
        engine->monitorSpectrum(id, nullptr);
    }
    drain();
    input.reset();
    history.releaseImage();
}

bool SpectrumLane::matches(Engine& engine, double bpm) const {
    return source.lock().get() == &engine && rate == engine.sampleRate() && tempo == bpm;
}

void SpectrumLane::drain() {
    stream.drain(*input, [this](int64 end, Buffer<float> power, bool) {
        history.write(end, power, stream.revision());
    });
}

RectangleList<int> SpectrumLane::update(double firstBeat, double beatsPerPixel, int width) {
    if (auto engine = source.lock()) {
        if (!input) {
            input = std::make_shared<Amaranth::StftInput>();
            engine->monitorSpectrum(id, input);
        } else {
            drain();
        }
        history.setCurrentRevision(engine->channelRevision(id));
    }
    return rasterize(firstBeat, beatsPerPixel, width);
}

const Image& SpectrumLane::image(double firstBeat, double beatsPerPixel, int width) {
    // A pan or zoom can repaint between transport ticks.
    rasterize(firstBeat, beatsPerPixel, width);
    return history.image();
}

RectangleList<int> SpectrumLane::rasterize(double firstBeat, double beatsPerPixel, int width) {
    const double samplesPerBeat = rate * 60. / tempo;
    return history.update(firstBeat * samplesPerBeat, beatsPerPixel * samplesPerBeat, width);
}

void Workspace::updateSpectra() {
    if (spectra.empty()) {
        return;
    }
    auto& engine = session.audio();
    const double bpm = session.project()["tempo"];
    for (auto& [id, lane] : spectra) {
        const auto area = spectrumBounds(lane.index);
        if (lane.index < firstRow || !area.intersects(timeline)) {
            if (lane.view) {
                lane.view->suspend();
            }
            continue;
        }
        if (lane.view && !lane.view->matches(engine, bpm)) {
            lane.view.reset();
        }
        if (!lane.view) {
            lane.view = std::make_shared<SpectrumLane>(engine, id, bpm);
        }
        const auto dirty = lane.view->update(firstBeat, span / area.getWidth(), area.getWidth());
        for (auto rect : dirty) {
            repaint(timeline.getIntersection(rect.translated(area.getX(), area.getY())));
        }
    }
}

}
