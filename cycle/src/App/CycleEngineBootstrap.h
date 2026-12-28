#pragma once

#include <memory>

class CurveTableLease;
class SingletonRepo;
class GuideCurveRuntime;
class GuideCurveGraphicSource;
class OscillatorLayerState;
class CycleMeshDocument;
class CycleEffectsDocument;
class CycleOscillatorDocument;
class CycleMorphDocument;
class CycleGraphicPositioner;
class CycleLayoutDocument;
class SynthAudioSource;
class PathRepo;
class Directories;
class CycleAudioPlayback;

namespace juce {
    class CriticalSection;
}

// Production composition only. Domain recipes, codecs and DSP stay in their owners.
// The phased API lets the original caller retain its exact insertion/section slots.
// Construction phases run once on the serialized control path before producers start.
class CycleEngineBootstrap final {
public:
    CycleEngineBootstrap();
    ~CycleEngineBootstrap();

    SingletonRepo& repository();
    GuideCurveRuntime& guideRuntime();
    SynthAudioSource& audioSource();
    CycleAudioPlayback& audioPlayback();
    CycleMorphDocument& morphDocument();
    CycleLayoutDocument& layoutDocument();
    // Optional file/UI services after cold construction. Reuse the original
    // configured locations and initialization without changing cold DSP startup.
    Directories& constructDirectories();

    void prepareEnvironment();
    void setConstants();
    void setDefaultSettings();
    void installAudioPlayback();
    void constructGuides();
    void constructSampleSource();
    void constructSynthBackend(int voiceSeedSalt);
    void installOscillatorDocument();
    void installEffectsDocument();
    void installMeshDocument();
    void installMorphDocument();
    void installLayoutDocument();
    void installPresetFileCommands();
    void constructEnvelopeRasterizers();
    void constructVisualDsp();
    void constructVisualDsp(PathRepo* paths, int scratchPanelResolution);
    void constructGraphicRasterizers();
    GuideCurveGraphicSource& constructGuideGraphicSource();
    bool hasGraphicRasterizers() const { return graphicRasterizersConstructed; }
    void bindGraphicGuides();
    // Optional after initialiseCold; C1 retains repository-driven init at its original slots.
    void initialiseGraphicServices();
    void seedInitialMeshes();
    void attachMeshDocument();
    void bindIrAudioSettings();
    void bindLayerNotifications();
    void quiesce();

    // Stable production end state: one engine-owned live morph document, shared by all projections.
    // No preset open, host preparation, pending-action drain or source selection.
    void initialiseCold(int voiceSeedSalt);

private:
    bool quiescent {};
    bool effectsBound {};
    bool graphicRasterizersConstructed {};
    SynthAudioSource* source {};
    CycleEffectsDocument* effectsDocument {};
    CycleOscillatorDocument* oscillatorDocument {};
    CycleMorphDocument* morph {};
    CycleLayoutDocument* layout {};
    Directories* directories {};
    GuideCurveGraphicSource* guideGraphic {};
    std::unique_ptr<juce::CriticalSection> retirementGate;
    std::unique_ptr<CurveTableLease> tables;
    std::unique_ptr<GuideCurveRuntime> guides;
    std::unique_ptr<OscillatorLayerState> oscillatorLayers;
    std::unique_ptr<CycleMeshDocument> meshDocument;
    std::unique_ptr<CycleAudioPlayback> playback;
    std::unique_ptr<CycleGraphicPositioner> graphicPositioner;
    // Repository consumers die before the external provider/layer owners and tables.
    std::unique_ptr<SingletonRepo> singletonRepo;
};
