#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <App/CyclePresetFileCommands.h>
#include <App/EnvelopeEditorState.h>
#include <App/EnvelopeMeshChooserSession.h>
#include <App/EnvelopeMeshCommands.h>
#include <App/GuideMeshChooserSession.h>
#include <App/GuideMeshCommands.h>
#include <App/SourceMeshChooserSession.h>
#include <App/SourceMeshCommands.h>
#include <Audio/GuideCurveLevelState.h>
#include <Audio/OscillatorLayerState.h>

#include "TimeAuthoringState.h"
#include "GraphicRefreshRoute.h"
#include "EraseSelectedCommand.h"

class CycleEngineBootstrap;
class UnisonEditorState;

namespace CycleQt {

class GuidePointEditor;
class EnvelopePointSelection;
class TimePointEditor;
class SpectrumPointSelection;
class WaveshaperPointEditor;
class WaveshaperAuthoring;
class IrModellerAuthoring;
class FlatPointEditor;
class SurfaceAuthoring;
class EnvelopeSurfaceAuthoring;
class VertexPropertiesEditor;
class VertexGuideEdits;
class ParameterEdits;
class MorphDragState;
class SourceLayerParameterEdits;
class PresetSessionPublication;

struct OperationCounts {
    std::size_t fileReads {};
    // Actual mesh JSON reads, including detached admission probes.
    std::size_t meshLoads {};
    // Successfully decoded/prepared production guide slots at document completion.
    std::size_t guideMeshLoads {};
    std::size_t guidePreparations {};
    std::size_t rasterizations {};
    std::size_t targetLookups {};
    std::size_t scalarPreparations {};
    std::size_t scalarWrites {};
    std::size_t historyEntries {};
    std::size_t parameterReads {};
    std::size_t parameterWrites {};
    std::size_t selectedCubeLookups {};
};

// One session per document, shared by its projections. All calls and owner
// notifications are serialized on the control thread. The engine and its shared
// playback owner outlive the session; pointer-free snapshots may outlive both.
class PresetSession {
    class Impl;

public:
    enum : unsigned {
        DocumentChanged = 1,
        SelectionChanged = 2,
        MorphChanged = 4,
        // Authored Time data was invalidated; its settled producer publishes samples.
        TimeCurveInvalidated = 8,
        EditStateChanged = 16,
        StateChanged = 32,
        DelayChanged = 64,
        OscillatorChanged = 128,
        GeometryChanged = 256,
        ReverbChanged = 512,
        EqualizerChanged = 1024,
        UnisonChanged = 2048,
        ErrorReported = 4096,
        ModulationChanged = 8192,
        WaveshaperChanged = 16384,
        IrModellerChanged = 32768,
        EnvelopeChanged = 65536,
        EnvelopeActivationChanged = 131072,
        EnvelopeGraphicChanged = 262144,
        EnvelopeGraphicGlobalChanged = 524288,
        SpectrumDomainChanged = 1048576,
        TimeLayerActiveChanged = 2097152,
        MagnitudeLayerActiveChanged = 4194304,
        PhaseLayerActiveChanged = 8388608,
        SpectralLayerModeChanged = 16777216,
        ScratchRoutingChanged = 33554432,
        TimeLayerParameterChanged = 1u << 26,
        MagnitudeLayerParameterChanged = 1u << 27,
        PhaseLayerParameterChanged = 1u << 28,
        TimeLayerParameterGraphicsChanged = 1u << 29,
        MagnitudeLayerParameterGraphicsChanged = 1u << 30,
        PhaseLayerParameterGraphicsChanged = 1u << 31
    };

    struct SourceLayerRefresh {
        using Graphics = GraphicRefreshRoute;

        MeshLibrary::LayerTarget target;
        bool selectedBindingChanged {};
        Graphics graphics { Graphics::Target };
        bool bindingPrepared {};
        int removedGuideIndex { -1 };
        // Original asynchronous IR raw/UI/FX request, not audio settlement.
        bool irSourceRequested {};
        std::optional<bool> irDetailReduced;
        std::shared_ptr<const void> preparedProduct;
    };

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void sessionChanged(unsigned changes) = 0;
        virtual void errorReported(const std::string&) {}
        // Owning refresh facts for commands without an original storage event.
        virtual void sourceLayerRefresh(const SourceLayerRefresh&) {}
        // Input-only retirement before an accepted Guide storage mutation.
        virtual void guideInputRetiring(const MeshLibrary::LayerTarget&) {}
        virtual void surfaceAuthoringChanged(unsigned) {}
        virtual void envelopeSurfaceChanged() {}
        // Focused inspector readout only; preserve peer authoring frames.
        virtual void vertexInspectorChanged() {}
        // Vertex visibility metadata only; preserve prepared authoring products.
        virtual void vertexDisplayChanged() {}
        // The global stage is stored; refresh through the existing graphic owners.
        virtual void processingStageChanged() {}
        // The global factor is stored and original detail state is restored.
        virtual void detailReductionChanged() {}
        // Input metadata changed; only pending intent requests graphic work.
        virtual void morphGestureChanged() {}
        // Quiet accepted values update controls without preparing graphics.
        virtual void morphControlChanged() {}
    };

    class Subscription final {
    public:
        ~Subscription();
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;

    private:
        friend class PresetSessionPublication;
        struct State;
        explicit Subscription(std::shared_ptr<State> state);
        std::shared_ptr<State> state;
    };

    explicit PresetSession(CycleEngineBootstrap& engine);
    ~PresetSession();

    PresetSession(const PresetSession&) = delete;
    PresetSession& operator=(const PresetSession&) = delete;

    // The listener outlives its subscription; disconnecting a projection never resets history.
    // Callbacks may destroy the session synchronously; remaining deliveries then retire.
    std::unique_ptr<Subscription> subscribe(Listener& listener);
    bool open(const std::string& path);
    CyclePresetFileCommands::Context captureFileContext() const;
    bool isCurrentFileContext(const CyclePresetFileCommands::Context& context) const;
    bool canSavePresetOverCurrent() const;
    std::string factoryEmptyFile() const;
    CyclePresetFileCommands::Result savePreset(CyclePresetFileCommands& commands,
            const CyclePresetFileCommands::Context& context);
    CyclePresetFileCommands::Result savePresetAs(CyclePresetFileCommands& commands,
            const CyclePresetFileCommands::SaveAsDefaults& defaults,
            const CyclePresetFileCommands::Request& request);
    bool selectLayer(int index);
    // Original Magnitude/Phase display navigation; no dirty/history/audio edit.
    bool selectSpectrumDomain(bool magnitude);
    bool selectSourceLayer(const MeshLibrary::LayerTarget& source, const MeshLibrary::LayerTarget& destination);
    // Original guide controls have no undo; accepted persistent changes remain dirty.
    bool setGuideLevel(const GuideCurveLevelState::Target& target,
                       GuideCurveLevelState::Parameter parameter, double value, bool refreshGraphics = true);
    // Finish restores authored detail; deferred graphics fill Single before restoring.
    bool refreshGuideLevels(const GuideCurveLevelState::Target& target, bool prepareTable = true);
    bool setOscillatorLayer(const OscillatorLayerState::Target& target, OscillatorLayerState::Edit edit, int value);
    bool commandOscillatorMode(const OscillatorLayerState::Target& target, int mode);
    bool setOscillatorScratch(const OscillatorLayerState::Target& source,
                              const OscillatorLayerState::ScratchTarget& destination);
    bool changeSourceLayerMembership(const MeshLibrary::LayerTarget& target, bool adding);
    bool changeGuideLayerMembership(const MeshLibrary::LayerTarget& target, bool adding);
    bool moveSourceLayer(const MeshLibrary::LayerTarget& target, bool up);
    SourceMeshChooserSession::Token openSourceMeshChooser(SourceMeshChooserSession& chooser,
            const MeshLibrary::LayerTarget& target);
    SourceMeshChooserSession::Result replaceSourceMesh(SourceMeshChooserSession& chooser,
            SourceMeshChooserSession::Token token, SourceMeshChooserSession::OwnedMesh mesh);
    SourceMeshCommands::Result pasteSourceMesh(SourceMeshCommands& commands, SourceMeshCommands::Token token);
    SourceMeshCommands::Result doubleSourceMesh(SourceMeshCommands& commands, SourceMeshCommands::Token token);
    GuideMeshChooserSession::Token openGuideMeshChooser(GuideMeshChooserSession& chooser,
            const MeshLibrary::LayerTarget& target);
    GuideMeshChooserSession::Result replaceGuideMesh(GuideMeshChooserSession& chooser,
            GuideMeshChooserSession::Token token, GuideMeshChooserSession::OwnedMesh mesh);
    GuideMeshCommands::Result pasteGuideMesh(GuideMeshCommands& commands, GuideMeshCommands::Token token);
    GuideMeshCommands::Result doubleGuideMesh(GuideMeshCommands& commands, GuideMeshCommands::Token token);
    EnvelopeMeshChooserSession::Token openEnvelopeMeshChooser(EnvelopeMeshChooserSession& chooser,
            const MeshLibrary::LayerTarget& target);
    EnvelopeMeshChooserSession::Result replaceEnvelopeMesh(EnvelopeMeshChooserSession& chooser,
            EnvelopeMeshChooserSession::Token token, EnvelopeMeshChooserSession::OwnedMesh mesh);
    EnvelopeMeshCommands::Result pasteEnvelopeMesh(EnvelopeMeshCommands& commands, EnvelopeMeshCommands::Token token);
    // A completion sink retains session identity, never the session itself.
    // Preview callers may publish after foreign observers retire their owner.
    std::function<void(const MeshLibrary::LayerTarget&)> envelopePreviewCompletion() const;
    // Explicit triple inspection intent is quiet; it never delivers live Blue.
    void setMorph(float time, float red, float blue);
    void setTime(double value);
    void setRed(double value);
    // A live Blue intent is delivered even when its accepted coordinate is unchanged.
    void setBlue(double value);
    // Toolkit control acceptance is separate from its queued live completion.
    bool acceptMorphControl(int dimension, double value);

    // Scalar inspection/edit target; the fallback index does not imply authored selection.
    int selectedVertex() const;
    bool selectVertex(int index);
    // Retire authored selection without resetting the scalar target or its history.
    void clearSelection();
    AuthoredVertex selectedVertexValues() const;
    // Resolve the library's actual authored selection, then copy eight native coordinate triples.
    // Projections refresh this on selection/document/geometry changes, not history or morph movement.
    std::optional<CubeSelectionSnapshot> selectedCube() const;
    bool canEditAmplitude() const;
    bool beginAmplitudeEdit();
    bool updateAmplitude(float value);
    bool commitAmplitudeEdit();
    bool cancelAmplitudeEdit();
    bool undo();
    bool redo();
    bool canUndo() const;
    bool canRedo() const;
    std::string undoDescription() const;
    std::string redoDescription() const;
    bool canSelectedCommand(SelectedCommandKind kind) const;
    SelectedCommand captureSelectedCommand(SelectedCommandKind kind) const;
    bool canEraseSelected() const;
    EraseSelectedCommand captureEraseSelected() const;
    bool isEditing() const;
    bool modified() const;
    // For persisted commands intentionally outside undo (the original enable toggle).
    // Call after releasing the command lock; optional flags publish its domain change.
    void markModified(unsigned changes = 0);
    void vertexDisplayChanged();
    void processingStageChanged();
    void detailReductionChanged();

    // Stable session-owned services; read values from the real engine owners.
    MorphDragState& morphDrag();
    GuidePointEditor& guidePoints();
    TimePointEditor& timePoints();
    EnvelopePointSelection& envelopePoints();
    SpectrumPointSelection& spectrumPoints();
    WaveshaperPointEditor& waveshaperPoints();
    WaveshaperAuthoring& waveshaperAuthoring();
    IrModellerAuthoring& irModellerAuthoring();
    FlatPointEditor& irModellerPoints();
    SurfaceAuthoring& surfaces();
    EnvelopeSurfaceAuthoring& envelopeSurfaceAuthoring();
    bool withEnvelopeInput(const std::function<bool(EnvelopePointSelection&)>& operation);
    void retireEnvelopeInput();
    bool applyEnvelopeCommand(const std::function<EnvelopeEditorState::Result()>& command);
    int authoringTool() const;
    bool selectAuthoringTool(int tool);
    VertexPropertiesEditor& vertexProperties();
    VertexGuideEdits& vertexGuides();
    ParameterEdits& delayEdits();
    ParameterEdits& reverbEdits();
    ParameterEdits& equalizerEdits();
    ParameterEdits& waveshaperEdits();
    ParameterEdits& irModellerEdits();
    ParameterEdits& oscillatorEdits();
    ParameterEdits& utilityEdits();
    SourceLayerParameterEdits& sourceLayerParameters(bool spectral);
    UnisonEditorState& unisonEditor();
    // Unison uses live source commands, not history actions, until its undo policy is migrated.
    void unisonChanged(bool persisted);
    // Navigation is clean; original persisted envelope commands intentionally lack undo.
    void envelopeChanged(const EnvelopeEditorState::Result& result);

    MorphCoordinates morph() const;
    const std::string& title() const;
    const std::string& error() const;
    int selectedLayer() const;
    const std::vector<std::string>& layerNames() const;
    int vertexCount() const;
    int cubeCount() const;
    OperationCounts operationCounts() const;

private:
    std::unique_ptr<Impl> impl;
};

}
