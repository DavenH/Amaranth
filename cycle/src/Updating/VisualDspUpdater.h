#pragma once

#include <App/SingletonAccessor.h>
#include <Design/Updating/Updateable.h>
#include <Obj/Ref.h>

#include "DynamicDetailUpdater.h"
#include "../UI/VisualDsp.h"

class Waveform3D;

// C1 scheduling only. Numeric recipes and storage belong to VisualDsp; this
// updater retains the original graph stages, resize timer and panel invalidation.
class VisualDspUpdater final :
        public SingletonAccessor
    ,   private Timer {
public:
    explicit VisualDspUpdater(SingletonRepo* repo);
    void init() override;
    void surfaceResized();

    Updateable* getEnvProcessor() { return &envProcessor; }
    Updateable* getFFTProcessor() { return &fftProcessor; }
    Updateable* getFXProcessor() { return &fxProcessor; }
    Updateable* getTimeProcessor() { return &timeProcessor; }

private:
    class GraphicProcessor final :
            public DynamicDetailUpdateable
        ,   public Updateable
        ,   public SingletonAccessor {
    public:
        GraphicProcessor(VisualDspUpdater& updater, SingletonRepo* repo, VisualDsp::StageType stage);
        void performUpdate(UpdateType updateType) override;

    private:
        VisualDspUpdater& updater;
        VisualDsp::StageType stage;
    };

    void prepareStage(VisualDsp::StageType stage);
    void timerCallback() override;

    GraphicProcessor envProcessor;
    GraphicProcessor fftProcessor;
    GraphicProcessor fxProcessor;
    GraphicProcessor timeProcessor;
    Ref<VisualDsp> processor;
    Ref<Waveform3D> surface;
};
