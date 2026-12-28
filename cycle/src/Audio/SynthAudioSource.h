#pragma once

#include <atomic>
#include <map>

#include <App/SingletonAccessor.h>
#include <Algo/FFT.h>
#include <Algo/HermiteResampler.h>
#include <Algo/Oversampler.h>
#include <Algo/Resampler.h>
#include <Audio/AudioHub.h>
#include <Audio/AudioSourceProcessor.h>
#include <Audio/CycleDsp/InternalRateBlockAdapter.h>
#include <Audio/CycleDsp/ModulationModel.h>
#include <Audio/SmoothedParameter.h>
#include <Array/RingBuffer.h>
#include "JuceHeader.h"

#include "Synthesizer.h"

#include "../Audio/Effects/Reverb.h"
#include "../Audio/Effects/IrModeller.h"
#include "../Audio/Effects/Delay.h"
#include "../Audio/Effects/Phaser.h"
#include "../Audio/Effects/Chorus.h"
#include "../Audio/Effects/WaveShaper.h"
#include "../Audio/Effects/Equalizer.h"
#include "../Audio/Effects/Unison.h"
#include "../Audio/Voices/SynthesizerVoice.h"
#include "../Curve/EnvRenderContext.h"

using std::map;
#undef Delay

class WavAudioSource;
class SynthFilterVoice;

namespace CycleDsp {
class SpectralStageCaptureSink;
}

class SynthSound:
        public SynthesiserSound
    ,	public SingletonAccessor
{
public:
    explicit SynthSound(SingletonRepo* repo);
    bool appliesToNote(int midiNoteNumber) override;
    bool appliesToChannel(int midiChannel) override;
};

class SynthAudioSource:
        public AudioSourceProcessor
    ,	public SingletonAccessor
    ,   public CycleDsp::ModulationModel::Sink
    ,	public AudioHub::SettingListener
{
public:
    SynthAudioSource(SingletonRepo* repo, int voiceSeedSalt);
    ~SynthAudioSource() override;

    void init() override;
    void allNotesOff();
    void calcDeclickEnvelope(double samplerate);
    void calcFades();
    void controlFreqChanged();
    void enablementChanged();
    void prepNewVoice();
    void prepareVoiceRasterizersAtSafeBoundary();
    void qualityChanged();
    void releaseResources() override;
    void paramChanged(int controller, float value);
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void processBlock(AudioSampleBuffer& buffer, MidiBuffer& midiMessages) override;
    void setEnvelopeMeshes(bool lock);
    void setModValue(double value);
    void setRandomSeedForTesting(int64 seed);
    void updateParametersToTargetForTesting();
    void setOutputGainForTesting(float gain);
    float getOutputGainForTesting() const { return getOutputGain(); }
    void setSpectralStageCaptureForTesting(
            CycleDsp::SpectralStageCaptureSink* capture) {
        spectralStageCapture = capture;
    }
    CycleDsp::SpectralStageCaptureSink* getSpectralStageCaptureForTesting() const {
        return spectralStageCapture;
    }
    void unisonOrderChanged();


    Effect* getDspEffect(int fxEnum);

    float getModValue();
    int getVoiceSeedSalt() const { return voiceSeedSalt; }
    float getOutputGain() const { return outputGainTarget.load(std::memory_order_relaxed); }
    float getVoiceLengthSeconds() const { return voiceLengthSeconds.load(std::memory_order_relaxed); }

    // Publishes mapped seconds without dispatching controllers to existing voices.
    void publishVoiceLengthSeconds(float seconds) { voiceLengthSeconds.store(seconds, std::memory_order_relaxed); }

    double getTempoScale() const	{ return tempoScale; 		}
    CycDelay& getDelay() 			{ return *delay; 			}
    Equalizer& getEqualizer()		{ return *equalizer; 		}
    Waveshaper& getWaveshaper() 	{ return *waveshaper; 		}
    IrModeller& getIrModeller() 	{ return *tubeModel; 		}
    Unison& getUnison() 			{ return *unison; 			}
    ReverbEffect& getReverb() 		{ return *reverb; 			}


    Buffer<float> getWorkBuffer() 	{ return workBuffer; 		}
    float getLastAudioLevel() const { return lastAudioLevel;	}
    float getLastModLevel() 		{ return modwRouteAction.getValue(); }
    int getControlFreq() 			{ return controlFreqAction.getValue(); }
    int getNumUnisonVoices() 		{ return unisonVoicesAction.getValue(); }

    void setLastBlueLevel(float lvl) { modwRouteAction.setValue(lvl); 	}
    void setPendingInitResampler() 	{ initResamplerAction.trigger(); 	}
    void setPendingGlobalChange() 	{ globalChangeAction.trigger(); 	}
    void setPendingGlobalRaster() 	{ globalRasterAction.trigger(); 	}
    void setPendingModRoute() 		{ modwRouteAction.trigger(); 		}

    void setUnison(Unison* unison)  			{ this->unison = unison; 		 }
    void setReverb(ReverbEffect* reverb) 		{ this->reverb = reverb; 		 }
    void setWaveshaper(Waveshaper* waveshaper) 	{ this->waveshaper = waveshaper; }
    void setDelay(CycDelay* delay) 				{ this->delay = delay; 			 }
    void setChorus(Chorus* chorus) 				{ this->chorus = chorus; 		 }
    void setEqualizer(Equalizer* equalizer) 	{ this->equalizer = equalizer; 	 }
    void setIrModeller(IrModeller* modeller) 	{ this->tubeModel = modeller; 	 }

    void initResampler();
    void deliver(float value, int voiceIndex, int outputId, int dim) override;
    void modulationChanged(float value, int voiceIndex, int outputId, int dim);
    Buffer<float> getScratchBuffer(int layerIndex);

    Synthesizer synth;

    Transform& getFFT(int sizePow2)
    {
        return ffts[sizeToIndex[sizePow2]];
    }

    /*
    IppsFFTSpec_R_32f* getFftSpec(int sizePow2)
    {
        if(sizeToIndex.find(sizePow2) == sizeToIndex.end())
            return 0;

        return fftspecs[sizeToIndex[sizePow2]];
    }
    */

    void updateTempoScale();
    void updateGlobality();
    void rasterizeGlobalEnvs();
    void renderGlobalEnvs(int internalSamples);
    void doAudioThreadUpdates() override;

private:
    // FFT and crossfade tables cover powers of two from 8 through MaxCyclePeriod.
    enum { numOctaves = 10 };

    enum
    {
        GlobalRasterAction = LastActionEnum
    ,	GlobalChangeAction
    ,	BufferSizeAction
    ,	SampleRateAction
    ,	RareSampleRateAction
    ,	QualityChangeAction
    ,	InitResamplerAction
    ,	UpdateCycleCachesAction
    ,	ControlFreqAction
    ,	UnisonVoicesAction
    ,	ModwRouteAction
    };

    const int voiceSeedSalt;

    float 	lastAudioLevel;
    float 	lastBlueLevel;
    double 	tempoScale;

    map<int, int> 		sizeToIndex;
    CycleDsp::InternalRateBlockAdapter internalRateBlockAdapter;
    // Audio-owned interpolation state, separate from the shared command target.
    SmoothedParameter 	volumeScale;
    std::atomic<float> outputGainTarget { 0.f };
    std::atomic<float> voiceLengthSeconds;
    ReadWriteBuffer	 	resampleAccum[2];
    Resampler 			sampleRateConverter[2];
    HermiteState		hermStates[2];
    StereoBuffer 		tempRendBuffer, resampBuff;

    Ref<Unison> 		unison;
    Ref<Waveshaper> 	waveshaper;
    Ref<IrModeller> 	tubeModel;
    Ref<ReverbEffect> 	reverb;
    Ref<CycDelay> 		delay;
    Ref<Phaser> 		phaser;
    Ref<Chorus> 		chorus;
    Ref<Equalizer> 		equalizer;

    PendingActionValue<bool>  	globalRasterAction;
    PendingActionValue<bool>  	globalChangeAction;
    PendingActionValue<bool>  	qualityChangeAction;
    PendingActionValue<bool>  	initResamplerAction;
    PendingActionValue<bool>  	updateCycleCachesAction;
    PendingActionValue<int>   	controlFreqAction;
    PendingActionValue<int>   	unisonVoicesAction;
    PendingActionValue<float> 	modwRouteAction;

    Array<PendingAction*> 		pendingActions;
    vector<EnvRenderContext>	globalScratch;

    ScopedAlloc<Float32> 		globalRenderMem;
    ScopedAlloc<Float32> 		workBuffer;
    ScopedAlloc<Float32> 		attackDeclick;
    ScopedAlloc<Float32> 		releaseDeclick;
    ScopedAlloc<Float32> 		angleDeltas;
    ScopedAlloc<Float32> 		tempMemory	[2];
    ScopedAlloc<Float32>		resamplingMemory;
    ScopedAlloc<Float32>		fadeMemory;

    Buffer<Float32> 			fadeIns	[numOctaves];
    Buffer<Float32> 			fadeOuts[numOctaves];
    Transform					ffts	[numOctaves];

    Array<Effect*> 				postProcessEffects;
    Array<SynthesizerVoice*>	voices;
    CycleDsp::SpectralStageCaptureSink* spectralStageCapture {};

    friend class CycleBasedVoice;
    friend class SynthesizerVoice;
    friend class SynthFilterVoice;
    friend class WavAudioSource;
};
