#pragma once

#include <map>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Inter/Interactor2D.h>
#include <Obj/Ref.h>
#include <UI/Widgets/IconButton.h>

#include "../App/EnvelopeEditorState.h"
#include "../App/EnvelopeGraphicSource.h"
#include "../UI/Widgets/Controls/LayerAddRemover.h"
#include "../UI/Widgets/Controls/LayerSelectionClient.h"
#include "../UI/Widgets/Controls/LayerSelectorPanel.h"

using std::map;

class Updater;
class SingletonRepo;
class EnvelopeMesh;
class Envelope2D;
class EnvRasterizer;
class SampleWrapper;

class EnvelopeInter2D :
        public Interactor2D,
        public Button::Listener,
        public LayerSelectionClient {
public:
    enum {
        CfgDynamic = static_cast<int>(EnvelopeEditorState::Configuration::Dynamic),

        CfgSyncTempo,
        CfgGlobal,
        CfgLogarithmic,

        CfgScale1_16x,
        CfgScale1_4x,
        CfgScale1_2x,
        CfgScale1x,
        CfgScale2x,
        CfgScale4x,
        CfgScale16x,
    };

    explicit EnvelopeInter2D(SingletonRepo* repo);
    ~EnvelopeInter2D() override;

    void init() override;
    void performUpdate(UpdateType updateType) override;
    bool doesMeshChangeWarrantGlobalUpdate() override;

    void showCoordinates() override;
    int getUpdateSource() override;

    /* envelope functions */

    /* callbacks */
    void buttonClicked(Button* button) override;

    // The original durable getter is distinct from getMesh() preview rendering.
    String getDefaultFolder();

    Mesh* getMesh() override;
    EnvelopeMesh* getCurrentMesh();
    EnvRasterizer* getRast(int envEnum);
    EnvRasterizer* getEnvRasterizer();
    EnvelopeGraphicSource& getGraphicSource() { return graphicSource; }
    void rebindRasterizersToCurrentMeshes();
    vector<VertCube*> getLinesToSlideOnSingleSelect() override;
    Button* getEnableButton() { return &enableButton; }

    bool addNewCube(float startTime, float x, float y, float curve) override;
    bool isCurrentMeshActive() override;
    bool isPitchEnvelope();
    bool shouldDoDimensionCheck() override;
    bool synchronizeEnvPoints(bool vertexIsLoopVert);
    Range<float> getVertexPhaseLimits(Vertex* vert) override;
    void adjustAddedLine(VertCube* addedLine) override;
    void delegateUpdate(bool performUpdate);
    void doExtraMouseDrag(const MouseEvent& e) override;
    void doExtraMouseUp() override;
    void doSustainReleaseChange(bool isSustain);
    void enablementsChanged();
    void layerChanged() override;
    void selectLayer(int index) override;
    void reset() override;
    void setEnabledHighlight(bool highlit);
    void switchedEnvelope(int envMesh, bool doUpdate = true, bool force = false);
    void syncEnvPointsImplicit();
    void toggleEnvelopePoint(Button* button);
    void triggerButton(int id);
    void updateHighlights();
    void updatePhaseLimit(float limit);
    void validateMesh() override;
    void waveOverlayChanged();

    int getLayerType() override;
    LayerSelectorPanel* getScratchSelector() { return &layerSelector; }

    void chooseConfigScale(int result, MeshLibrary::EnvProps* props);
    PopupMenu configurationMenu(int group) const;

private:
    friend class Envelope2D;
    friend class Updater;

    bool commitSpecializedPencilCreate(const std::vector<Intercept>& fitted, const MorphPosition& morph) override;
    void showConfigurationMenu();
    void finishEnvelopeCommand(const EnvelopeEditorState::Result& result);
    void finishScratchMembership(bool globalRefresh);
    void finishEnvelopeEnablement();

    EnvelopeGraphicSource graphicSource;
    EnvelopeEditorState envelopeEditor;
    Ref<Envelope2D> envPanel;

    IconButton volumeIcon;
    IconButton pitchIcon;
    IconButton wavePitchIcon;
    IconButton scratchIcon;
    IconButton configIcon;

    IconButton loopIcon;
    IconButton sustainIcon;
    IconButton enableButton;

    IconButton contractIcon;
    IconButton expandIcon;

    LayerSelectorPanel layerSelector;
    LayerAddRemover addRemover;

    Mesh backupMesh;
    map<int, int> meshToSlider;

    JUCE_DECLARE_WEAK_REFERENCEABLE(EnvelopeInter2D)
};
