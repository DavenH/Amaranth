#pragma once

#include <App/SingletonAccessor.h>
#include <Obj/Ref.h>
#include <UI/Widgets/IconButton.h>
#include <Util/MicroTimer.h>

#include "../../App/CycleTransport.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"

class MorphPanel;

class PlaybackPanel :
        public Button::Listener
    ,   public juce::Component
    ,   public MultiTimer
    ,   public SingletonAccessor
    ,   private CycleTransport::Host {
public:
    enum { MainTimerId, ReleaseTimerId };

    explicit PlaybackPanel(SingletonRepo* repo);

    void paint(Graphics& graphics) override;
    void resized() override;
    void mouseEnter(const MouseEvent& event) override;
    void mouseDrag(const MouseEvent& event) override;
    void mouseDown(const MouseEvent& event) override;
    void mouseUp(const MouseEvent& event) override;
    void update(const MouseEvent& event);
    void primaryDimensionChanged();
    void buttonClicked(Button* button) override;
    Component* getComponent(int which);
    void init() override;

    float getProgress() const;
    void setProgress(float position, bool updateMorphPanel = true);
    void doPostCallback();
    void updateView();
    void resetPlayback(bool update);
    void stopPlayback();
    bool startPlayback();
    bool isPlaying();
    void update() {}
    void stopAudio();
    void startAudio();
    void setAudioPosition();
    void setXAndUpdate(float position);
    float getX();
    void togglePlayback();
    void timerCallback(int id) override;
    float getScratchPosition(int channel);
    double getEnvelopePos() const { return transport.envelopePosition(); }

private:
    int auditionKey() const override;
    void updatePrimarySlider(float position) override;
    void publishPosition() override;
    void setPlayingState(bool playing) override;
    void setTimer(CycleTransport::Timer timer, bool running) override;
    void startClock() override;
    void initialTick() override;
    void repaintEnvelope() override;
    void zoomPrimaryRange(bool attack);

    CycleTransport transport;
    MicroTimer clock;
    Ref<MorphPanel> morphPanel;
    Ref<TimeRasterizer> timeRasterizer;
    Ref<SpectRasterizer> freqRasterizer;
    Ref<PhaseRasterizer> phaseRasterizer;
    IconButton attkZoomIcon;
    IconButton zoomOutIcon;
    Image eye;
};
