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
    ,   history (stream, rate, {}) {
    if (id == "master") {
        waveform.emplace(stream);
    }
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
        if (waveform) {
            waveform->write(end, stream);
        }
    });
    if (auto engine = source.lock()) {
        const auto revision = engine->channelRevision(id);
        history.setCurrentRevision(revision);
        if (waveform) {
            waveform->setCurrentRevision(revision);
        }
    }
}

void SpectrumLane::setMasterView(bool spectrum, bool light) {
    Amaranth::SignalHistory* next = &history;
    if (!spectrum && waveform) {
        next = &*waveform;
    }
    if (next != display) {
        releaseImage();
        display = next;
    }
    display->setLightBackground(light);
}

const Image& SpectrumLane::image(double firstBeat, double beatsPerPixel, int width) {
    // A pan or zoom can repaint between transport ticks.
    rasterize(firstBeat, beatsPerPixel, width);
    return display->image();
}

RectangleList<int> SpectrumLane::rasterize(double firstBeat, double beatsPerPixel, int width) {
    const double samplesPerBeat = rate * 60. / tempo;
    return display->update(firstBeat * samplesPerBeat, beatsPerPixel * samplesPerBeat, width);
}

Workspace::Area Workspace::masterButton() const {
    return masterLane.isEmpty() ? Area() : Area(81, masterLane.getCentreY() - 10, 23, 21);
}

void Workspace::toggleSpectrum(Tree track, int index) {
    const auto id = track["id"].toString();
    if (track.hasType("master")) {
        masterSpectrum = !masterSpectrum;
        updateSpectra();
        repaint(masterLane);
        return;
    }
    if (spectra.erase(id) == 0) {
        spectra[id].index = index;
    }
    resized();
    updateSpectra();
}

void Workspace::paintSpectrumButton(Graphics& g, Area button, bool enabled, Colour tint) {
    g.setColour(enabled ? palette.areaSelection : button == controlHover ? palette.border : palette.raisedSurface);
    g.fillRoundedRectangle(button.toFloat(), 3.f);
    g.setColour(enabled ? palette.text : tint);
    int x = button.getX() + 5;
    for (int height : { 6, 12, 9, 4, 7 }) {
        g.fillRect(x, button.getBottom() - 5 - height, 2, height);
        x += 3;
    }
}

void Workspace::paintMaster(Graphics& g) {
    auto area = masterLane.withTrimmedLeft(laneStart());
    const auto& master = spectra.at("master");
    const auto controls = masterLane.withWidth(laneStart());
    if (g.clipRegionIntersects(controls)) {
        g.setColour(palette.surface.interpolatedWith(palette.master, 0.25f));
        g.fillRect(controls);
        paintTexture(g, controls);
        g.setColour(palette.master);
        g.fillRect(masterLane.withWidth(5));
        g.setFont(FontOptions(14.f, Font::bold));
        g.drawText("Master", controls.withTrimmedLeft(11), Justification::centredLeft);
        paintSpectrumButton(g, masterButton(), masterSpectrum, palette.master);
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
    if (master.view) {
        const auto& image = master.view->image(firstBeat, span / area.getWidth(), area.getWidth());
        g.drawImage(image, area.withTrimmedBottom(1).toFloat(), RectanglePlacement::stretchToFit);
    }
    g.setColour(palette.mesa ? palette.text : Colours::white);
    Amaranth::PlaybackCursor::paint(g, playheadX(displayBeat), (float) area.getY(), (float) area.getBottom(), 0.f);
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
        const bool master = id == "master";
        if (master) {
            lane.view->setMasterView(masterSpectrum, palette.mesa);
        }
        const auto area = master ? masterLane.withTrimmedLeft(laneStart()) : spectrumBounds(lane.index);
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
