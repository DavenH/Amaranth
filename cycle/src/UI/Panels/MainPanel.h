#pragma once

#include <array>
#include <set>
#include <vector>

#include <App/CycleLayoutDocument.h>
#include <App/SingletonAccessor.h>
#include <App/WaveDragTarget.h>
#include <Obj/Ref.h>
#include <UI/Widgets/TabbedSelector.h>

#include "../Layout/CycleLayout.h"

using std::vector;
using std::set;

class AudioSourceRepo;
class BannerPanel;
class Bounded;
class BoundWrapper;
class ConfigPanel;
class Console;
class GuideCurvePanel;
class DerivativePanel;
class Dragger;
class EffectPanel;
class Envelope2D;
class Envelope3D;
class GeneralControls;
class KeyboardInputHandler;
class MidiKeyboard;
class MorphPanel;
class OpenGLBase;
class Panel;
class PanelPair;
class PlaybackPanel;
class PresetPage;
class PropertiesPanel;
class Spectrum2D;
class Spectrum3D;
class VertexPropertiesPanel;
class Waveform2D;
class Waveform3D;
class ZoomPanel;

class DelayUI;
class EqualizerUI;
class IrModellerUI;
class OpenGLPanel;
class OpenGLPanel3D;
class PhaserUI;
class ReverbUI;
class SharedPanelCanvas;
class UnisonUI;
class WaveshaperUI;

namespace WorkspacePresentation {
struct Frame;
}

class PanelGroup {
public:
    Panel* 		panel;
    Bounded* 	bounds;
    OpenGLBase* gl;

    PanelGroup() : panel(nullptr), bounds(nullptr), gl(nullptr) {}
    PanelGroup(Panel* p, Bounded* bo, OpenGLBase* gl) : panel(p), bounds(bo), gl(gl){}
};

class MainPanel :
        public juce::Component
    ,	public TabbedSelector::Listener
    ,	public ComponentMovementWatcher
    ,	public WaveDragTarget
    , 	public MultiTimer
    ,   private CycleLayoutDocument::Listener {
public:
    enum Borders {
        zBord = CycleLayout::zBord,
        xsBord = CycleLayout::xsBord,
        sBord = CycleLayout::sBord,
        mBord = CycleLayout::mBord,
        mmBord = CycleLayout::mmBord,
        lBord = CycleLayout::lBord
    };

    enum ViewMode {
        UnifiedView,
        CollapsedView,

        NumViewModes
    };

    enum BottomTabs {
        TabWaveform,
        TabEffects,
        TabPresets
    };

    enum TopTabs {
        TabSpectrum,
        TabGuideCurves,
    };

    enum TimerIds {
        BoundsCheckId,
        DelayedRepaint
    };

    enum {
        CompWaveform2DZoomH,
        CompWaveform2DZoomW
    };

    explicit MainPanel(SingletonRepo* repo);
    ~MainPanel() override;

    void init() override;
    void resized() override;

    void paint(Graphics& g) override;
    bool keyPressed(const KeyPress& key) override;
    void tabSelected(TabbedSelector* selector, Bounded* callbackComponent) override;

    void initialisePanels();
    void initialiseExtendedView();
    void initialiseMainView();
    void initialiseFXView();

    void toggleWaveform2DComponents(bool add);
    void toggleEffectComponents(bool add);
    void togglePresetPage(bool add);
    void toggleEffectsWaveform2DPresets(int toShow);
    void toggleGuideCurves(bool add);
    void toggleF2D(bool add);
    void toggleF2DGuide(bool wantToShowGuide);
    void toggleEnvPanel(bool wantToShow3D);
    void toggleDraggers(bool showCollapsed);

    void triggerTabClick(int tab);
    void resetTabToWaveform();

    Bounded* getFocusedComponent();
    void addCorePanels();
    void attachVisibleComponents();
    void childBoundsChanged (Component *child) override;
    void childrenChanged() override;
    void componentMovedOrResized (bool wasMoved, bool wasResized) override;
    void componentPeerChanged() override;
    void componentVisibilityChanged() override;
    void detachVisibleComponents();

    void envelopeVisibilityChanged();
    void panelComponentsChanged();

    void focusGained(FocusChangeType type) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseEnter(const MouseEvent& e) override;
    void removeListeners();
    void repaintAll();
    void setAttachNextResize(bool should) { attachNextResize = should; }
    void setPlayerComponents();
    void setPrimaryDimension(int view, bool performUpdate);
    void switchedRenderingMode(bool doUpdate);
    void timerCallback(int timerId) override;
    void triggerDelayedRepaint();

    Component* getComponent(int which);
    bool& getForceResizeFlag() { return forceResize; }

private:
    void layoutRatiosChanged(const CycleLayoutDocument::Change& change) override;
    void initialiseLayoutPairs(CycleLayout::Group group);
    void bindLayoutDraggers(CycleLayout::Group group);
    void rebindLayoutPair(CycleLayout::Pair id);
    Bounded* layoutTarget(const CycleLayout::Region& region) const;
    Dragger* layoutDragger(CycleLayout::Dragger id) const;
    PanelPair* layoutPair(CycleLayout::Pair id) const { return layoutPairs[static_cast<std::size_t>(id)]; }

    WorkspacePresentation::Frame workspaceFrame() const;

    void attachComponent(PanelGroup& group);
    void detachComponent(PanelGroup& group);
    void updateSharedCanvasBounds();
    void updateSharedCanvasRegistry();
    void viewModeSwitched();

    class ItrFocus {
    public:
        ItrFocus(Panel* c, Bounded* b) : source(c), bounds(b) {}
        Panel* source;
        Bounded* bounds;
    };

    Bounded* presetPageBounds;
    std::array<Bounded*, CycleLayout::leafCount> layoutLeaves {};
    std::array<PanelPair*, CycleLayout::pairCount> layoutPairs {};

    TabbedSelector* topRightTabs;
    TabbedSelector* bottomTabs;
    TabbedSelector* topTabs;

    BoundWrapper* envCtrlBounds;
    BannerPanel* bannerPanel;

    BoundWrapper* keybBounds;
    BoundWrapper* genBounds;
    BoundWrapper* consBounds;
    BoundWrapper* modBounds;
    BoundWrapper* playbackBounds;

    BoundWrapper* spectCtrlBounds;
    BoundWrapper* surfCtrlBounds;
    BoundWrapper* guideCtrlBounds;
    BoundWrapper* tubeCtrlBoundsB;

//	Bounded* tubeCtrlBounds;
//	Bounded* envCtrlABounds;
//	Bounded* envCtrlBBounds;

    BoundWrapper* derivBounds;
    BoundWrapper* propsBounds;
    BoundWrapper* unisonBounds;
    BoundWrapper* bnrBounds;
    BoundWrapper* menuBounds;
    BoundWrapper* oscCtrlBounds;
    BoundWrapper* reverbBounds;
    BoundWrapper* delayBounds;
    BoundWrapper* eqBounds;
    BoundWrapper* wsCtrlBounds;
    BoundWrapper* cv_botTabBounds;
    BoundWrapper* cv_topTabBounds;

    MenuBarComponent* menuBar;

    Dragger* xv_topBotDragger;
    Dragger* xv_spectSurfDragger;
    Dragger* xv_envDfmImpDragger;
    Dragger* xv_dfmImpDragger;
    Dragger* xv_wholeDragger;

    Dragger* cv_wholeDragger;
    Dragger* cv_middleDragger;

    Dragger* cv_envSpectDragger;
    Dragger* cv_spectSurfDragger;

    // singleton references
    Ref<VertexPropertiesPanel> vtxPropsPanel;
    Ref<GeneralControls> generalControls;
    Ref<Console> console;
    Ref<MorphPanel> morphPanel;
    Ref<PlaybackPanel> playbackPanel;
    Ref<Waveform3D> waveform3D;
    Ref<Waveform2D> waveform2D;
    Ref<PresetPage> presetPage;
    Ref<Spectrum2D> spectrum2D;
    Ref<Spectrum3D> spectrum3D;
    Ref<Envelope2D> envelope2D;
    Ref<Envelope3D> envelope3D;
    Ref<DerivativePanel> derivPanel;
    Ref<GuideCurvePanel> guideCurvePanel;

    Ref<IrModellerUI> irModelUI;
    Ref<WaveshaperUI> waveshaperUI;
    Ref<UnisonUI> unisonUI;
    Ref<ReverbUI> reverbUI;
    Ref<DelayUI> delayUI;
    Ref<EqualizerUI> eqUI;
    Ref<MidiKeyboard> keyboard;
    std::unique_ptr<SharedPanelCanvas> sharedCanvas;

    PanelGroup wave2DGroup, surfGroup, spectGroup2, spectGroup3, envGroup2, envGroup3, wshpGroup, irGroup, guideCurveGroup;
    Array<PanelGroup*> panelGroups;

    OwnedArray<Deletable> deletable;
    OwnedArray<Component> deletableComponents;

    set<Bounded*> toOutline;

    bool initialized, gainedFocus, needsRepaint, forceResize, attachNextResize;
    float f2dEffectsWidth;
    CycleLayout::State layoutState;
    juce::WeakReference<CycleLayoutDocument> layoutDocument;
    std::unique_ptr<CycleLayoutDocument::Subscription> layoutSubscription;
    std::uint64_t layoutGeneration {};

    ViewMode viewMode;
    Image bufferedImage;
    Bounded* focusedPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainPanel);
};
