#pragma once

#include <memory>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MemoryPool.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <Util/LogRegions.h>
#include <Curve/CurveTableLease.h>

#include "RealSourceTrace.h"
#include "../../CycleMeshDocument.h"
#include "../../CycleEffectsDocument.h"
#include "../../CycleOscillatorDocument.h"
#include "../../../Audio/GuideCurveRuntime.h"
#include "../../../Audio/ModulationService.h"
#include "../../../Audio/OscillatorLayerState.h"

namespace RealSourceTestSupport {
    class RuntimeRepo : public SingletonRepo {
    public:
        RuntimeRepo();
        void bind(SingletonAccessor& object);
        void forgetBindings();
    };

    class HeadlessRealSource {
        juce::ScopedJuceInitialiser_GUI events;
        CurveTableLease curves;

    public:
        explicit HeadlessRealSource(const juce::var& input);
        ~HeadlessRealSource();

        void load(const juce::var& input);
        static juce::var smokeInput();

        RuntimeRepo repo;
        AppConstants constants { &repo };
        Settings settings { &repo };
        Document document { &repo };
        EditWatcher watcher { &repo };
        MeshLibrary library { &repo };
        AudioHub hub { &repo };
        MemoryPool memory { &repo };
        LogRegions regions { &repo };
        ModulationService modulation { &repo };
        CycDelay delay { &repo };
        Unison unison { &repo };
        ReverbEffect reverb { &repo };
        Equalizer equalizer { &repo };
        IrModeller ir { &repo };
        Waveshaper waveshaper { &repo };
        std::unique_ptr<GuideCurveRuntime> guides;
        std::unique_ptr<SynthAudioSource> source;
        std::unique_ptr<OscillatorLayerState> layers;
        std::unique_ptr<CycleMeshDocument> meshDocument;
        std::unique_ptr<CycleEffectsDocument> effectsDocument;
        std::unique_ptr<CycleOscillatorDocument> oscillatorDocument;

    private:
        void seedLibrary();
        void initializeProcessors();
        void attachDocument();

    };
}
