#include "UI/SpectrumLane.h"
#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

SpectrumLane::SpectrumLane(Engine& engine, const String& track, double bpm) :
        source  (engine.weak_from_this())
    ,   id      (track)
    ,   rate    (engine.sampleRate())
    ,   tempo   (bpm)
    ,   input   (std::make_shared<Amaranth::StftInput>())
    ,   history (stream, rate, {}) {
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

void SpectrumLane::update() {
    stream.drain(*input, [this](int64 end, Buffer<float> power, bool) {
        history.write(end, power, stream.revision());
    });
    if (auto engine = source.lock()) {
        history.setCurrentRevision(engine->channelRevision(id));
    }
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
        if (lane.view && !lane.view->matches(engine, bpm)) {
            lane.view.reset();
        }
        if (!lane.view) {
            lane.view = std::make_shared<SpectrumLane>(engine, id, bpm);
        }
        lane.view->update();
        const auto area = spectrumBounds(lane.index);
        if (lane.index < firstRow || !area.intersects(timeline)) {
            lane.view->releaseImage();
            continue;
        }
        const auto dirty = lane.view->rasterize(firstBeat, span / area.getWidth(), area.getWidth());
        for (auto rect : dirty) {
            repaint(timeline.getIntersection(rect.translated(area.getX(), area.getY())));
        }
    }
}

}
