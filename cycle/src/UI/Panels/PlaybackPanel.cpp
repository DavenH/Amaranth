#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Rasterization/Policies/Graphic/GraphicPlaybackPreparation.h>
#include <Definitions.h>
#include <UI/IConsole.h>
#include <UI/MiscGraphics.h>

#include "PlaybackPanel.h"
#include "Console.h"
#include "DerivativePanel.h"
#include "GeneralControls.h"
#include "Morphing/MorphPanel.h"
#include "../../App/CycleTour.h"
#include "../../Inter/SpectrumInter2D.h"
#include "../../Inter/WaveformInter2D.h"
#include "../Presentation/PlaybackPresentation.h"
#include "../VertexPanels/Envelope2D.h"
#include "../VertexPanels/Envelope3D.h"
#include "../VertexPanels/Spectrum2D.h"
#include "../VertexPanels/Spectrum3D.h"
#include "../VertexPanels/Waveform2D.h"
#include "../VertexPanels/Waveform3D.h"
#include "../Widgets/MidiKeyboard.h"
#include "../../Util/CycleEnums.h"

namespace {

void refreshZoomedSurface(Panel& panel) {
    panel.updateBackground(false);
    panel.bakeTexturesNextRepaint();
    panel.repaint();
}

}

PlaybackPanel::PlaybackPanel(SingletonRepo* repo) :
        SingletonAccessor (repo, "PlaybackPanel")
    ,   transport         (*repo, *this)
    ,   attkZoomIcon      (6, 2, this, repo, "Zoom to attack")
    ,   zoomOutIcon       (6, 3, this, repo, "Zoom out to sustain region") {
    eye = getObj(MiscGraphics).getIcon(3, 7);
    addAndMakeVisible(&attkZoomIcon);
    addAndMakeVisible(&zoomOutIcon);
}

void PlaybackPanel::init() {
    timeRasterizer = &getObj(TimeRasterizer);
    freqRasterizer = &getObj(SpectRasterizer);
    phaseRasterizer = &getObj(PhaseRasterizer);
    morphPanel = &getObj(MorphPanel);
}

void PlaybackPanel::buttonClicked(Button* button) {
    if (button != &attkZoomIcon && button != &zoomOutIcon) {
        repaint();
        return;
    }
    const bool attack = button == &attkZoomIcon;
    zoomPrimaryRange(attack);
    auto& waveform = getObj(Waveform3D);
    auto& spectrum = getObj(Spectrum3D);
    waveform.getZoomPanel()->doZoomAction(attack ? ZoomPanel::ZoomToAttack : ZoomPanel::ZoomToFull);
    if (!attack) {
        spectrum.getZoomPanel()->zoomToFull();
    }
    const auto source = waveform.getZoomPanel()->getZoomRect();
    auto& destination = spectrum.getZoomPanel()->getZoomRect();
    destination.x = source.x;
    destination.w = source.w;
    spectrum.getZoomPanel()->panelZoomChanged(false);
    refreshZoomedSurface(waveform);
    refreshZoomedSurface(spectrum);
    getObj(Envelope2D).getZoomPanel()->doZoomAction(attack ? ZoomPanel::ZoomToAttack : ZoomPanel::ZoomToFull);
    repaint();
}

void PlaybackPanel::zoomPrimaryRange(bool attack) {
    const int axis = getSetting(CurrentMorphAxis);
    morphPanel->setViewDepth(axis, PlaybackPresentation::zoomDepth(attack, morphPanel->getDepth(axis)));
    transport.setProgress(0.f, true);
    morphPanel->repaint();
}

juce::Component* PlaybackPanel::getComponent(int which) {
    switch (which) {
        case CycleTour::TargPlaybackSurface:    return this;
        case CycleTour::TargPlaybackZoomAttack: return &attkZoomIcon;
        case CycleTour::TargPlaybackZoomFull:   return &zoomOutIcon;
        default:                              return nullptr;
    }
}

void PlaybackPanel::paint(Graphics& graphics) {
    auto& waveform = getObj(Waveform3D);
    const auto frame = PlaybackPresentation::frame(getWidth(), getHeight(), transport.progress(),
            morphPanel->getPrimaryViewDepth(), waveform.getViewportBounds(), waveform.getZoomPanel()->rect,
            { eye.getWidth(), eye.getHeight() });
    PlaybackPresentation::paint(graphics, frame, eye);
}

void PlaybackPanel::resized() {
    const auto controls = PlaybackPresentation::controls(getWidth(), getHeight());
    attkZoomIcon.setBounds(controls.attack);
    zoomOutIcon.setBounds(controls.full);
}

void PlaybackPanel::mouseDown(const MouseEvent& event) {
    update(event);
    repaint();
}

void PlaybackPanel::mouseEnter(const MouseEvent&) {
    getObj(Console).updateAll("Set playback position (left), Set view depth (right)",
                             {}, MouseUsage(true, false, true, true));
}

void PlaybackPanel::mouseDrag(const MouseEvent& event) {
    update(event);
    repaint();
}

void PlaybackPanel::mouseUp(const MouseEvent&) {
    morphPanel->repaint();
}

void PlaybackPanel::update(const MouseEvent& event) {
    auto& waveform = getObj(Waveform3D);
    const int axis = getSetting(CurrentMorphAxis);
    const float position = PlaybackPresentation::pointerPosition(event.x, waveform.getViewportBounds(),
                                                                waveform.getZoomPanel()->rect);
    const auto edit = PlaybackPresentation::pointerEdit(event.mods.isLeftButtonDown(),
            event.mods.isRightButtonDown(), event.mods.isMiddleButtonDown(), position,
            transport.progress(), morphPanel->getDepth(axis));
    if (edit.action == PlaybackPresentation::PointerAction::Position) {
        transport.setProgress(edit.value);
    } else if (edit.action == PlaybackPresentation::PointerAction::Depth) {
        morphPanel->setViewDepth(axis, edit.value);
        getObj(Waveform2D).repaint();
        getObj(Spectrum2D).repaint();
        if (edit.repaintMorph) {
            morphPanel->repaint();
        }
    }
}

void PlaybackPanel::doPostCallback() {
    using Preparation = Cycle::Rasterization::GraphicPlaybackPreparation;
    morphPanel->updateCurrentSliderNoCallback(transport.progress());
    Preparation::update(*timeRasterizer, Preparation::Domain::Time);
    Preparation::update(*freqRasterizer, Preparation::Domain::Magnitude);
    Preparation::update(*phaseRasterizer, Preparation::Domain::Phase);
    getObj(DerivativePanel).calcDerivative();
}

void PlaybackPanel::updateView() {
    getObj(WaveformInter2D).performUpdate(Update);
    getObj(WaveformInter2D).locateClosestElement();
    getObj(SpectrumInter2D).performUpdate(Update);
    getObj(SpectrumInter2D).locateClosestElement();
    getObj(Spectrum3D).repaint();
    getObj(Waveform3D).repaint();
    if (getSetting(CurrentMorphAxis) == Vertex::Time) {
        getObj(Envelope2D).repaint();
    } else {
        getObj(Envelope3D).repaint();
    }
    getObj(DerivativePanel).repaint();
    repaint();
}

void PlaybackPanel::timerCallback(int id) {
    jassert(!isTimerRunning(MainTimerId) || !isTimerRunning(ReleaseTimerId));
    clock.stop();
    const float delta = clock.getDeltaTime();
    clock.start();
    transport.tick(id == MainTimerId ? CycleTransport::Timer::Main : CycleTransport::Timer::Release, delta);
}

int PlaybackPanel::auditionKey() const { return getObj(MidiKeyboard).getAuditionKey(); }
void PlaybackPanel::updatePrimarySlider(float position) { morphPanel->updateCurrentSliderNoCallback(position); }
void PlaybackPanel::setPlayingState(bool playing) {
    if (playing) {
        getObj(GeneralControls).setPlayStarted();
    } else {
        getObj(GeneralControls).setPlayStopped();
    }
}
void PlaybackPanel::setTimer(CycleTransport::Timer timer, bool running) {
    const int id = timer == CycleTransport::Timer::Main ? MainTimerId : ReleaseTimerId;
    if (running) {
        startTimer(id, CycleTransport::timerIntervalMilliseconds);
    } else {
        stopTimer(id);
    }
}
void PlaybackPanel::publishPosition() {
    doPostCallback();
    updateView();
}
void PlaybackPanel::startClock() { clock.start(); }
void PlaybackPanel::initialTick() { timerCallback(MainTimerId); }
void PlaybackPanel::repaintEnvelope() { getObj(Envelope2D).repaint(); }

float PlaybackPanel::getProgress() const { return transport.progress(); }
float PlaybackPanel::getX() { return transport.progress(); }
bool PlaybackPanel::isPlaying() { return transport.isPlaying(); }
void PlaybackPanel::setProgress(float position, bool updateMorphPanel) { transport.setProgress(position, updateMorphPanel); }
void PlaybackPanel::setXAndUpdate(float position) { transport.setXAndUpdate(position); }
void PlaybackPanel::resetPlayback(bool update) { transport.resetPlayback(update); }
void PlaybackPanel::stopPlayback() { transport.stopPlayback(); }
bool PlaybackPanel::startPlayback() { return transport.startPlayback(); }
void PlaybackPanel::togglePlayback() { transport.togglePlayback(); }
void PlaybackPanel::startAudio() { transport.startAudio(); }
void PlaybackPanel::stopAudio() { transport.stopAudio(); }
void PlaybackPanel::setAudioPosition() { transport.setAudioPosition(); }
float PlaybackPanel::getScratchPosition(int channel) { return transport.scratchPosition(channel); }
void PlaybackPanel::primaryDimensionChanged() { transport.setXAndUpdate(morphPanel->getValue(getSetting(CurrentMorphAxis))); }
