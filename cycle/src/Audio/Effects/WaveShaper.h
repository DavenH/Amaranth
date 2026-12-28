#pragma once

#include <Algo/Oversampler.h>
#include <Array/ScopedAlloc.h>
#include <Audio/PluginProcessor.h>
#include <Audio/SmoothedParameter.h>
#include <Audio/WaveshaperTransfer.h>
#include <Curve/Rasterization/Rasterizer/Rasterizer.h>
#include <Obj/Ref.h>
#include <Util/NumberUtils.h>

#include "AudioEffect.h"

class WaveshaperUI;

class Waveshaper :
        public Effect
  #if PLUGIN_MODE
    ,   public PluginProcessor::LatencyAdder
  #endif
{
public:
    enum { Preamp, Postamp, numWaveshaperParams };
    enum { tableResolution = WaveshaperTransfer::tableResolution };
    static const int maxOversampleFactor = 8;

    explicit Waveshaper(SingletonRepo* repo);

    void init() override;

    bool doesGraphicOversample();
    bool isEnabled() const override;
    int getLatencySamples();
  #if PLUGIN_MODE
    int getLatency(bool) override { return getLatencySamples(); }
  #endif
    void rasterizeTable();
    void clearTable() { transfer.clearTable(); }
    void processBuffer(AudioSampleBuffer& audioBuffer) override;
    void processVertexBuffer(Buffer<Float32> outputBuffer);
    void updateSmoothedParameters(int deltaSamples);
    void updateParametersToTarget();
    bool doParamChange(int param, double value, bool doFurtherUpdate) override;
    void audioThreadUpdate() override;
    void clearGraphicDelayLine();

    void setPendingOversampleFactor(int factor);
    void setRasterizer(Rasterization::Rasterizer* rasterizer);
    void setUI(WaveshaperUI* comp)					{ this->ui = comp; 								 			}
    int getOversampleFactor() const					{ return oversamplers[graphicOvspIndex]->getOversampleFactor(); }

    void linInterpTable(float& value) {
        value = transfer.lookup(value);
    }

    static double calcPostamp(double value)	{ return NumberUtils::fromDecibels(45 * (2 * value - 1)); 	}
    static double calcPreamp(double value)	{ return calcPostamp(value); 								}

private:
    static const int graphicOvspIndex = 2;
    int pendingOversampleFactor;

    Rasterization::Rasterizer* waveformProvider {};
    Ref<WaveshaperUI> ui;

    Buffer<float> workBuffer;
    ScopedAlloc<Float32> rampBuffer;
    ScopedAlloc<Float32> graphicOversampleBuf;
    ScopedAlloc<Float32> oversampleBuffers;
    WaveshaperTransfer transfer;

    OwnedArray<Oversampler> oversamplers;
    CriticalSection graphicLock;

    SmoothedParameter preamp;
    SmoothedParameter postamp;
};
