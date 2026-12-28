#include <iterator>
#include <optional>

#include <Design/Updating/Updater.h>
#include <Inter/EnvelopeInter3D.h>
#include <Inter/SpectrumInter3D.h>
#include <Inter/WaveformInter3D.h>
#include <UI/IConsole.h>
#include <UI/Layout/Bounded.h>
#include <UI/Layout/BoundWrapper.h>
#include <UI/Layout/Dragger.h>
#include <UI/Layout/PanelPair.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/OpenGLPanel.h>
#include <UI/Panels/OpenGLPanel3D.h>
#include <UI/Panels/SharedPanelCanvas.h>
#include <UI/Panels/ZoomPanel.h>
#include <Util/ScopedBooleanSwitcher.h>
#include <Util/Util.h>

#include "BannerPanel.h"
#include "Console.h"
#include "DerivativePanel.h"
#include "GeneralControls.h"
#include "MainPanel.h"
#include "../../App/CycleMorphDocument.h"

#include <Updating/CycleUpdater.h>

#include "Morphing/MorphPanel.h"
#include "OscControlPanel.h"
#include "PlaybackPanel.h"
#include "SynthMenuBarModel.h"
#include "VertexPropertiesPanel.h"

#include "../CycleDefs.h"
#include "../Dialogs/PresetPage.h"
#include "../Effects/DelayUI.h"
#include "../Effects/EqualizerUI.h"
#include "../Effects/IrModellerUI.h"
#include "../Effects/ReverbUI.h"
#include "../Effects/UnisonUI.h"
#include "../Effects/WaveshaperUI.h"
#include "../Presentation/WorkspacePresentation.h"
#include "../VertexPanels/GuideCurvePanel.h"
#include "../VertexPanels/Envelope2D.h"
#include "../VertexPanels/Envelope3D.h"
#include "../VertexPanels/Spectrum2D.h"
#include "../VertexPanels/Spectrum3D.h"
#include "../VertexPanels/Waveform2D.h"
#include "../VertexPanels/Waveform3D.h"
#include "../VisualDsp.h"
#include "../Widgets/Controls/ControlsPanel.h"
#include "../Widgets/MidiKeyboard.h"

#include "../../App/Dialogs.h"
#include "../../App/CycleTour.h"
#include "../../App/KeyboardInputHandler.h"
#include "../../Audio/Effects/Reverb.h"
#include "../../Audio/Effects/WaveShaper.h"

using LayoutPair = CycleLayout::Pair;
using LayoutGroup = CycleLayout::Group;
using LayoutDragger = CycleLayout::Dragger;

MainPanel::MainPanel(SingletonRepo* repo) :
        ComponentMovementWatcher(this)
    ,   SingletonAccessor   (repo, "MainPanel")
    ,   WaveDragTarget      (repo)
    ,   initialized         (false)
    ,   gainedFocus         (false)
    ,   needsRepaint        (true)
    ,   forceResize         (false)
    ,   attachNextResize    (false)
    ,   viewMode            (CollapsedView)
    ,   focusedPanel        (nullptr)
{}

MainPanel::~MainPanel() {
    layoutSubscription.reset();
    stopTimer(BoundsCheckId);
    stopTimer(DelayedRepaint);
    detachVisibleComponents();

    removeListeners();
}

void MainPanel::init() {
    delayUI			= &getObj(DelayUI);
    derivPanel		= &getObj(DerivativePanel);
    guideCurvePanel	= &getObj(GuideCurvePanel);
    envelope2D 		= &getObj(Envelope2D);
    envelope3D		= &getObj(Envelope3D);
    eqUI			= &getObj(EqualizerUI);
    generalControls = &getObj(GeneralControls);
    irModelUI		= &getObj(IrModellerUI);
    keyboard		= &getObj(MidiKeyboard);
    morphPanel 		= &getObj(MorphPanel);
    playbackPanel	= &getObj(PlaybackPanel);
    presetPage		= &getObj(PresetPage);
    reverbUI		= &getObj(ReverbUI);
    spectrum2D 		= &getObj(Spectrum2D);
    spectrum3D 		= &getObj(Spectrum3D);
    unisonUI		= &getObj(UnisonUI);
    vtxPropsPanel	= &getObj(VertexPropertiesPanel);
    waveform2D 		= &getObj(Waveform2D);
    waveform3D 		= &getObj(Waveform3D);
    waveshaperUI	= &getObj(WaveshaperUI);
    console 		= &getObj(Console);
    sharedCanvas    = std::make_unique<SharedPanelCanvas>();
    auto& document = getObj(CycleLayoutDocument);
    layoutDocument = &document;
    layoutState.ratios = document.ratios();

    initialisePanels();
    layoutSubscription = document.subscribe(*this);
}

void MainPanel::tabSelected(TabbedSelector* selector, Bounded* callbackComponent) {
    if (selector == bottomTabs) {
        toggleEffectsWaveform2DPresets(callbackComponent == layoutPair(LayoutPair::wave2DPair) ? 0 :
                                     callbackComponent == layoutPair(LayoutPair::ev_bottomRight) ? 1 : 2);
    } else if (selector == topTabs) {
        toggleF2DGuide(callbackComponent == layoutPair(LayoutPair::guideCurvePair));
    } else if (selector == topRightTabs) {
        toggleEnvPanel(callbackComponent == envelope3D->getZoomPanel());
    }
}

void MainPanel::initialisePanels() {
    keyboard->setLowestVisibleKey(2 * 12);
    this->setWantsKeyboardFocus(true);

    addAndMakeVisible(sharedCanvas.get());

    juce::Component* spectCtrls = spectrum3D->getControlsComponent();
    juce::Component* surfCtrls  = waveform3D->getControlsComponent();
    juce::Component* envCtrls   = envelope2D->getControlsComponent();
    juce::Component* guideCurveCtrls  = guideCurvePanel->getControlsComponent();
    juce::Component* irmodCtrls = irModelUI->getControlsComponent();
    juce::Component* wshpCtrls  = waveshaperUI->getControlsPanel();

    auto& updater = getObj(CycleUpdater);

    bottomTabs			= new TabbedSelector(repo);
    topTabs				= new TabbedSelector(repo);
    topRightTabs		= new TabbedSelector(repo);

    oscCtrlBounds	 	= new BoundWrapper(&getObj(OscControlPanel));
    menuBar 			= new MenuBarComponent(&getObj(SynthMenuBarModel));
    bannerPanel			= new BannerPanel(repo);

    cv_middleDragger 	= new Dragger(repo);
    cv_envSpectDragger 	= new Dragger(repo);
    cv_wholeDragger 	= new Dragger(repo);
    cv_spectSurfDragger = new Dragger(repo);

    cv_envSpectDragger->addListener(spectrum3D);
    cv_wholeDragger->addListener(spectrum3D);
    cv_wholeDragger->addListener(waveform3D);
    cv_spectSurfDragger->addListener(spectrum3D);
    cv_spectSurfDragger->addListener(waveform3D);

    consBounds 			= new BoundWrapper(console);
    modBounds 			= new BoundWrapper(morphPanel);
    keybBounds 			= new BoundWrapper(keyboard);
    playbackBounds 		= new BoundWrapper(playbackPanel);
    genBounds 			= new BoundWrapper(generalControls);

    surfCtrlBounds		= new BoundWrapper(surfCtrls);
    spectCtrlBounds		= new BoundWrapper(spectCtrls);
    guideCtrlBounds		= new BoundWrapper(guideCurveCtrls);
    tubeCtrlBoundsB		= new BoundWrapper(irmodCtrls);
    envCtrlBounds		= new BoundWrapper(envCtrls);
    wsCtrlBounds		= new BoundWrapper(wshpCtrls);

    derivBounds 		= new BoundWrapper(derivPanel);
    propsBounds 		= new BoundWrapper(vtxPropsPanel);
    unisonBounds 		= new BoundWrapper(unisonUI);
    reverbBounds		= new BoundWrapper(reverbUI);
    delayBounds			= new BoundWrapper(delayUI);
    eqBounds			= new BoundWrapper(eqUI);
    bnrBounds 			= new BoundWrapper(bannerPanel);
    menuBounds 			= new BoundWrapper(menuBar);
    presetPageBounds	= new BoundWrapper(presetPage);
    cv_botTabBounds		= new BoundWrapper(bottomTabs);
    cv_topTabBounds		= new BoundWrapper(topTabs);

    layoutLeaves = {{
        derivBounds, waveform2D->getZoomPanel(), spectCtrlBounds, spectrum3D->getZoomPanel(),
        surfCtrlBounds, waveform3D->getZoomPanel(), envCtrlBounds, envelope2D->getZoomPanel(),
        envelope3D->getZoomPanel(), guideCtrlBounds, guideCurvePanel->getZoomPanel(), tubeCtrlBoundsB,
        irModelUI->getZoomPanel(), wsCtrlBounds, waveshaperUI->getZoomPanel(), genBounds,
        keybBounds, oscCtrlBounds, modBounds, menuBounds, consBounds, spectrum2D->getZoomPanel(),
        cv_topTabBounds, propsBounds, cv_botTabBounds, playbackBounds, unisonBounds, eqBounds,
        reverbBounds, delayBounds, presetPageBounds, bnrBounds
    }};
    layoutState.envelope = getSetting(CurrentMorphAxis) == Vertex::Time
            ? CycleLayout::Envelope::TwoD : CycleLayout::Envelope::ThreeD;
    initialiseLayoutPairs(LayoutGroup::Reusable);

    panelGroups.add(&wave2DGroup);
    panelGroups.add(&surfGroup);
    panelGroups.add(&spectGroup2);
    panelGroups.add(&spectGroup3);
    panelGroups.add(&envGroup2);
    panelGroups.add(&envGroup3);
    panelGroups.add(&wshpGroup);
    panelGroups.add(&irGroup);
    panelGroups.add(&guideCurveGroup);

    initialiseMainView();
    initialiseFXView();
    initialiseExtendedView();

    String cmdStr("ctrl");

  #ifdef JUCE_MAC
    cmdStr = L"\u2318";
  #endif

    bottomTabs->addTab("Waveform", layoutPair(LayoutPair::wave2DPair), cmdStr + "-r");
    bottomTabs->addTab("Effects", layoutPair(LayoutPair::ev_bottomRight), cmdStr + "-f");
    bottomTabs->addTab("Presets", 	presetPageBounds, "p");
    bottomTabs->setSelectedTab(TabWaveform);
    bottomTabs->addListener(this);

    topTabs->addTab("Spectrum", spectrum2D->getZoomPanel());
    topTabs->addTab("Guide Curves", layoutPair(LayoutPair::guideCurvePair));
    topTabs->setSelectedTab(TabSpectrum);
    topTabs->addListener(this);

    addCorePanels();
    setMouseCursor(MouseCursor::CrosshairCursor);

    for (const auto& region : WorkspacePresentation::outlinedRegions()) {
        toOutline.insert(layoutTarget(region));
    }

    for (auto* pair : layoutPairs) {
        deletable.add(pair);
    }

    Deletable* deleteMe[] = {
        topRightTabs, bottomTabs, topTabs,
        bannerPanel, envCtrlBounds, keybBounds, genBounds, consBounds, modBounds, playbackBounds, spectCtrlBounds,
        surfCtrlBounds, guideCtrlBounds, tubeCtrlBoundsB,
        derivBounds, propsBounds, unisonBounds, bnrBounds, menuBounds, oscCtrlBounds, reverbBounds,
        delayBounds, eqBounds, wsCtrlBounds, cv_botTabBounds, cv_topTabBounds, xv_topBotDragger,
        xv_spectSurfDragger, xv_envDfmImpDragger, xv_dfmImpDragger, xv_wholeDragger, cv_wholeDragger,
        cv_middleDragger, cv_envSpectDragger, cv_spectSurfDragger,
    };

    for (auto ptr : deleteMe) {
        deletable.add(ptr);
    }

    deletableComponents.add(menuBar);
    updateSharedCanvasBounds();
    updateSharedCanvasRegistry();
    initialized = true;
}

void MainPanel::initialiseMainView() {
    initialiseLayoutPairs(LayoutGroup::Collapsed);
    bindLayoutDraggers(LayoutGroup::Collapsed);
}

void MainPanel::initialiseExtendedView() {
    initialiseLayoutPairs(LayoutGroup::Unified);

    xv_spectSurfDragger	= new Dragger(repo);
    xv_topBotDragger	= new Dragger(repo);
    xv_wholeDragger 	= new Dragger(repo);
    xv_envDfmImpDragger	= new Dragger(repo);
    xv_dfmImpDragger	= new Dragger(repo);

    xv_spectSurfDragger->addListener(spectrum3D);
    xv_spectSurfDragger->addListener(waveform3D);
    xv_topBotDragger->addListener(spectrum3D);
    xv_topBotDragger->addListener(waveform3D);
    xv_topBotDragger->addListener(envelope3D);
    xv_wholeDragger->addListener(spectrum3D);
    xv_wholeDragger->addListener(waveform3D);

    bindLayoutDraggers(LayoutGroup::Unified);
}

void MainPanel::initialiseFXView() {
    initialiseLayoutPairs(LayoutGroup::Effects);
}

void MainPanel::initialiseLayoutPairs(LayoutGroup group) {
    for (std::size_t index = 0; index < layoutPairs.size(); ++index) {
        const auto split = CycleLayout::specification(static_cast<LayoutPair>(index), layoutState);
        if (split.group != group) {
            continue;
        }

        const auto& limits = split.constraints;
        layoutPairs[index] = new PanelPair(
                repo, layoutTarget(split.first), layoutTarget(split.second), split.sideBySide,
                split.portion, split.name, split.border,
                limits.minFirst, limits.maxFirst, limits.minSecond, limits.maxSecond);
    }
}

Bounded* MainPanel::layoutTarget(const CycleLayout::Region& region) const {
    if (const auto* leaf = std::get_if<CycleLayout::Leaf>(&region)) {
        return layoutLeaves[static_cast<std::size_t>(*leaf)];
    }

    return layoutPair(std::get<LayoutPair>(region));
}

Dragger* MainPanel::layoutDragger(LayoutDragger id) const {
    static constexpr std::array<Dragger* MainPanel::*, CycleLayout::draggerCount> bindings {{
        &MainPanel::cv_wholeDragger, &MainPanel::cv_middleDragger, &MainPanel::cv_envSpectDragger,
        &MainPanel::cv_spectSurfDragger, &MainPanel::xv_wholeDragger, &MainPanel::xv_topBotDragger,
        &MainPanel::xv_spectSurfDragger, &MainPanel::xv_envDfmImpDragger, &MainPanel::xv_dfmImpDragger
    }};

    return this->*bindings[static_cast<std::size_t>(id)];
}

void MainPanel::bindLayoutDraggers(LayoutGroup group) {
    for (std::size_t index = 0; index < layoutPairs.size(); ++index) {
        const auto split = CycleLayout::specification(static_cast<LayoutPair>(index), layoutState);
        if (split.group == group && split.dragger != LayoutDragger::Count) {
            auto* dragger = layoutDragger(split.dragger);
            layoutPairs[index]->setDragger(dragger);
            dragger->setPortionInput([document = layoutDocument, id = split.dragger](float portion) {
                if (auto* owner = document.get()) {
                    owner->setPortion(id, portion);
                }
            });
        }
    }
}

void MainPanel::layoutRatiosChanged(const CycleLayoutDocument::Change& change) {
    if (change.generation <= layoutGeneration) {
        return;
    }
    layoutGeneration = change.generation;
    layoutState.ratios = change.ratios;
    if (!initialized) {
        return;
    }
    if (change.fromRestore) {
        for (std::size_t index = 0; index < CycleLayout::draggerCount; ++index) {
            const auto binding = CycleLayout::draggerBinding(static_cast<LayoutDragger>(index));
            layoutPair(binding.pair)->setPortion(change.ratios.*binding.ratio);
        }
        const ScopedValueSetter<bool> force(forceResize, true);
        resized();
    } else {
        const auto binding = CycleLayout::draggerBinding(change.dragger);
        auto* pair = layoutPair(binding.pair);
        pair->setPortion(change.ratios.*binding.ratio);
        const auto group = viewMode == CollapsedView ? LayoutGroup::Collapsed : LayoutGroup::Unified;
        if (CycleLayout::specification(binding.pair, layoutState).group == group) {
            pair->resized();
        }
    }
}

void MainPanel::rebindLayoutPair(LayoutPair id) {
    const auto split = CycleLayout::specification(id, layoutState);
    auto* pair = layoutPair(id);
    pair->setFirst(layoutTarget(split.first));
    pair->setSecond(layoutTarget(split.second));
    pair->resized();
}

void MainPanel::viewModeSwitched() {
    info("view mode switched to: " << viewMode << "\n");

    bool showingWaveform 	= bottomTabs->getSelectedId() == TabWaveform;
    bool showingGuideCurves = topTabs->getSelectedId() == TabGuideCurves;

    if (viewMode == CollapsedView) {
        addAndMakeVisible(bottomTabs);
        addAndMakeVisible(topTabs);
        addAndMakeVisible(bannerPanel);

        toOutline.insert(bnrBounds);

        showingWaveform ?
        toggleEffectComponents(false) :
        toggleWaveform2DComponents(false);

        showingGuideCurves ?
        toggleF2D(false) :
        toggleGuideCurves(false);

        layoutState.top = showingGuideCurves ? CycleLayout::Top::GuideCurves : CycleLayout::Top::Spectrum;
        rebindLayoutPair(LayoutPair::cv_middlePair);

        toggleDraggers(true);
    } else {
        removeChildComponent(topTabs);
        removeChildComponent(bottomTabs);
        removeChildComponent(bannerPanel);

        toOutline.erase(bnrBounds);

        showingWaveform ?
        toggleEffectComponents(true) :
        toggleWaveform2DComponents(true);

        showingGuideCurves ?
        toggleF2D(true) :
        toggleGuideCurves(true);

        toggleDraggers(false);
    }
}

void MainPanel::resized() {
    if (!initialized || getWidth() == 0) {
        return;
    }

    needsRepaint = true;

    const auto frame = CycleLayout::frame(getWidth(), getHeight());
    const auto& bounds = frame.bounds;
    const ViewMode oldView = viewMode;
    viewMode = frame.view == CycleLayout::View::Collapsed ? CollapsedView : UnifiedView;

    if (oldView != viewMode) {
        viewModeSwitched();
    }

    PanelPair* pair = layoutPair(frame.root);

    if (bounds.width != pair->getWidth() || bounds.height != pair->getHeight() || forceResize || oldView != viewMode) {
        pair->setBounds(bounds.x, bounds.y, bounds.width, bounds.height);

        if (Util::assignAndWereDifferent(attachNextResize, false)) {
            attachVisibleComponents();
        }

        stopTimer(BoundsCheckId);
        startTimer(BoundsCheckId, 200);
    }

    updateSharedCanvasBounds();
    updateSharedCanvasRegistry();

    keyboard->setLowestVisibleKey(36);
}

void MainPanel::detachComponent(PanelGroup& group) {
    return;
//	GLParent* parent = group.gl;
//
//	if(parent != nullptr)
//	{
//		parent->detach();
//
//	  #ifdef SINGLE_OPENGL_THREAD
//		getObj(MasterRenderer).removeContext(parent, group.panel->getName());
//	  #endif
//	}
}

void MainPanel::attachComponent(PanelGroup& group) {
    OpenGLBase* parent = group.gl;
    if (parent != nullptr) {
        parent->attach();
    }
}

void MainPanel::attachVisibleComponents() {
    info("Attaching visible components\n");

    for (auto group : panelGroups) {
        attachComponent(*group);
    }

    updateSharedCanvasRegistry();
}

void MainPanel::detachVisibleComponents() {
    for (auto group : panelGroups) {
        if (group == nullptr || group->gl == nullptr || group->panel == nullptr) {
            continue;
        }

        group->panel->deactivateContext();
    }
}

void MainPanel::updateSharedCanvasBounds() {
    if (sharedCanvas == nullptr) {
        return;
    }

    sharedCanvas->setBounds(getLocalBounds());
    sharedCanvas->toBack();
}

void MainPanel::updateSharedCanvasRegistry() {
    if (sharedCanvas == nullptr) {
        return;
    }

    auto& compositor = sharedCanvas->getCompositor();
    set<Panel*> registeredPanels;

    for (auto group : panelGroups) {
        if (group == nullptr || group->panel == nullptr) {
            continue;
        }

        registeredPanels.insert(group->panel);

        Rectangle<int> bounds;
        bool visible = false;

        if (group->bounds != nullptr) {
            bounds = group->bounds->getBounds();
            visible = bounds.getWidth() > 0 && bounds.getHeight() > 0;
        } else if (Component* component = group->panel->getComponent()) {
            bounds = component->getBounds();
            visible = component->isVisible();
        }

        sharedCanvas->registerOrUpdatePanel(group->panel, bounds, visible);
    }

    vector<Panel*> stalePanels;

    for (const auto& entry : compositor.getEntries()) {
        if (registeredPanels.count(entry.panel) == 0) {
            stalePanels.push_back(entry.panel);
        }
    }

    for (auto* panel : stalePanels) {
        sharedCanvas->removePanel(panel);
    }
}

WorkspacePresentation::Frame MainPanel::workspaceFrame() const {
    vector<PanelSplitGeometry::Rect> regions;
    regions.reserve(toOutline.size());

    for (auto* bounds : toOutline) {
        regions.push_back({ bounds->getX(), bounds->getY(), bounds->getWidth(), bounds->getHeight() });
    }

    std::optional<PanelSplitGeometry::Rect> focus;
    if (focusedPanel != nullptr) {
        focus.emplace(PanelSplitGeometry::Rect {
            focusedPanel->getX(), focusedPanel->getY(), focusedPanel->getWidth(), focusedPanel->getHeight()
        });
    }

    return WorkspacePresentation::frame(regions, focus);
}

void MainPanel::paint(Graphics& g) {
    if (isShowing() && !gainedFocus && !hasKeyboardFocus(true)) {
        if (getScreenBounds().contains(Desktop::getMousePosition())) {
            grabKeyboardFocus();
            gainedFocus = true;
        }
    }

  #if PLUGIN_MODE
    g.fillAll(Colours::black);
  #endif

    const auto frame = workspaceFrame();
    for (const auto& stroke : frame.strokes) {
        g.setColour(stroke.colour);
        g.drawRect(stroke.bounds, stroke.thickness);
    }

    if (frame.focus) {
        g.setColour(frame.focus->colour);
        getObj(MiscGraphics).drawCorneredRectangle(g, frame.focus->bounds, frame.focus->cornerSize);
    }

    needsRepaint = false;
}

bool MainPanel::keyPressed(const KeyPress& key) {
    return getObj(KeyboardInputHandler).keyPressed(key, this);
}

void MainPanel::toggleWaveform2DComponents(bool add) {
    if (add) {
        addAndMakeVisible(derivPanel);
        addAndMakeVisible(waveform2D->getZoomPanel());
    } else {
        removeChildComponent(waveform2D->getZoomPanel());
        removeChildComponent(derivPanel);
    }
}

void MainPanel::toggleEffectComponents(bool add) {
    if (add) {
        toOutline.insert(layoutPair(LayoutPair::wshpPair));
        toOutline.insert(layoutPair(LayoutPair::irmodPair));
        toOutline.insert(unisonBounds);
        toOutline.insert(delayBounds);
        toOutline.insert(reverbBounds);
        toOutline.insert(eqBounds);

        addAndMakeVisible(waveshaperUI->getZoomPanel());
        addAndMakeVisible(waveshaperUI->getControlsPanel());
        addAndMakeVisible(irModelUI->getZoomPanel());
        addAndMakeVisible(irModelUI->getControlsComponent());
        addAndMakeVisible(unisonUI);
        addAndMakeVisible(reverbUI);
        addAndMakeVisible(delayUI);
        addAndMakeVisible(eqUI);
    } else {
        removeChildComponent(waveshaperUI->getZoomPanel());
        removeChildComponent(waveshaperUI->getControlsPanel());
        removeChildComponent(irModelUI->getZoomPanel());
        removeChildComponent(irModelUI->getControlsComponent());
        removeChildComponent(unisonUI);
        removeChildComponent(reverbUI);
        removeChildComponent(eqUI);
        removeChildComponent(delayUI);

        toOutline.erase(layoutPair(LayoutPair::wshpPair));
        toOutline.erase(layoutPair(LayoutPair::irmodPair));
        toOutline.erase(unisonBounds);
        toOutline.erase(delayBounds);
        toOutline.erase(reverbBounds);
        toOutline.erase(eqBounds);
    }
}

void MainPanel::togglePresetPage(bool add) {
}

void MainPanel::toggleEffectsWaveform2DPresets(int toShow) {
    if (toShow == TabWaveform) {
        toggleEffectComponents(false);
        togglePresetPage(false);

        layoutState.bottom = CycleLayout::Bottom::Waveform;
        rebindLayoutPair(LayoutPair::cv_bottomPair);

        toggleWaveform2DComponents(true);
    } else if (toShow == TabEffects) {
        toggleWaveform2DComponents(false);
        togglePresetPage(false);

        layoutState.bottom = CycleLayout::Bottom::Effects;
        rebindLayoutPair(LayoutPair::cv_bottomPair);

        toggleEffectComponents(true);
    } else if (toShow == TabPresets) {
        getObj(Dialogs).showPresetBrowserModal();
    }

    focusedPanel = nullptr;
    needsRepaint = true;

    repaint();
}

void MainPanel::toggleGuideCurves(bool add) {
    if (add) {
        addAndMakeVisible(guideCurvePanel->getZoomPanel());
        addAndMakeVisible(guideCurvePanel->getControlsComponent());

        toOutline.insert(layoutPair(LayoutPair::guideCurvePair));
    } else {
        removeChildComponent(guideCurvePanel->getZoomPanel());
        removeChildComponent(guideCurvePanel->getControlsComponent());

        toOutline.erase(layoutPair(LayoutPair::guideCurvePair));
    }
}

void MainPanel::toggleF2D(bool add) {
    if (add) {
        addAndMakeVisible(spectrum2D->getZoomPanel());
        toOutline.insert(spectrum2D->getZoomPanel());
    } else {
        removeChildComponent(spectrum2D->getZoomPanel());
        toOutline.erase(spectrum2D->getZoomPanel());
    }
}

void MainPanel::toggleF2DGuide(bool wantToShowGuideCurves) {
    if (wantToShowGuideCurves) {
        toggleF2D(false);

        layoutState.top = CycleLayout::Top::GuideCurves;
        rebindLayoutPair(LayoutPair::cv_middlePair);

        toggleGuideCurves(true);
    } else {
        toggleGuideCurves(false);

        layoutState.top = CycleLayout::Top::Spectrum;
        rebindLayoutPair(LayoutPair::cv_middlePair);

        toggleF2D(true);
    }

    focusedPanel = nullptr;
    needsRepaint = true;

    repaint();
}

void MainPanel::toggleEnvPanel(bool wantToShow3D) {
    if (wantToShow3D) {
        removeChildComponent(envelope2D->getZoomPanel());

        layoutState.envelope = CycleLayout::Envelope::ThreeD;
        rebindLayoutPair(LayoutPair::envPair);

        addAndMakeVisible(envelope3D->getZoomPanel());
    } else {
        removeChildComponent(envelope3D->getZoomPanel());

        layoutState.envelope = CycleLayout::Envelope::TwoD;
        rebindLayoutPair(LayoutPair::envPair);

        addAndMakeVisible(envelope2D->getZoomPanel());
    }

    envelopeVisibilityChanged();

    envelope2D->updateBackground(false);
    focusedPanel = nullptr;
    needsRepaint = true;

    repaint();
}

void MainPanel::mouseEnter(const MouseEvent& e) {
}

static bool isEventFromPanelComponent(Component* panelComponent, Component* eventComponent) {
    return panelComponent != nullptr
        && (panelComponent == eventComponent || panelComponent->isParentOf(eventComponent));
}

void MainPanel::mouseDown(const MouseEvent& e) {
    grabKeyboardFocus();

    Component* origin = e.eventComponent;
    Bounded* oldFocusComp = focusedPanel;

    for (auto group : panelGroups) {
        if (group == nullptr) {
            continue;
        }

        if (isEventFromPanelComponent(group->panel->getComponent(), origin)) {
            focusedPanel = group->bounds;
            getObj(VertexPropertiesPanel).setSelectedAndCaller(group->panel->getInteractor());
        }
    }

    if (focusedPanel != oldFocusComp) {
        needsRepaint = true;
        repaint();
    }
}

Bounded* MainPanel::getFocusedComponent() {
    return focusedPanel;
}

void MainPanel::removeListeners() {
    if (menuBar != nullptr) {
        menuBar->setModel(nullptr);
    }
}

void MainPanel::childrenChanged() {
    needsRepaint = true;
}

void MainPanel::childBoundsChanged(Component* child) {
    needsRepaint = true;
}

void MainPanel::addCorePanels() {
    Component* spectCtrls  	= spectrum3D->getControlsComponent();
    Component* surfCtrls 	= waveform3D->getControlsComponent();
    Component* envCtrls  	= envelope2D->getControlsComponent();

    addAndMakeVisible(derivPanel);
    addAndMakeVisible(spectrum3D->getZoomPanel());
    addAndMakeVisible(spectrum2D->getZoomPanel());

    if (getSetting(CurrentMorphAxis) == Vertex::Time) {
        addAndMakeVisible(envelope2D->getZoomPanel());
    } else {
        addAndMakeVisible(envelope3D->getZoomPanel());
    }

    addAndMakeVisible(playbackPanel);
    addAndMakeVisible(waveform2D->getZoomPanel());
    addAndMakeVisible(waveform3D->getZoomPanel());

    addAndMakeVisible(console);
    addAndMakeVisible(menuBar);
    addAndMakeVisible(morphPanel);
    addAndMakeVisible(vtxPropsPanel);
    addAndMakeVisible(keyboard);
    addAndMakeVisible(generalControls);

    addAndMakeVisible(spectCtrls);
    addAndMakeVisible(surfCtrls);
    addAndMakeVisible(envCtrls);

    toggleDraggers(false);

    addAndMakeVisible(&getObj(OscControlPanel));
    addAndMakeVisible(waveshaperUI->getControlsPanel());
    addAndMakeVisible(irModelUI->getControlsComponent());
    addAndMakeVisible(guideCurvePanel->getControlsComponent());
    addAndMakeVisible(guideCurvePanel->getZoomPanel());
    addAndMakeVisible(irModelUI->getZoomPanel());
    addAndMakeVisible(waveshaperUI->getZoomPanel());
    addAndMakeVisible(unisonUI);
    addAndMakeVisible(reverbUI);
    addAndMakeVisible(delayUI);
    addAndMakeVisible(eqUI);
    addAndMakeVisible(presetPage);
}

void MainPanel::setPlayerComponents() {
    addAndMakeVisible(console);
    addAndMakeVisible(keyboard);
}

void MainPanel::triggerTabClick(int tab) {
    bottomTabs->selectTab(tab);
}

void MainPanel::toggleDraggers(bool showCollapsed) {
    if (showCollapsed) {
        removeChildComponent(xv_wholeDragger);
        removeChildComponent(xv_topBotDragger);
        removeChildComponent(xv_spectSurfDragger);
        removeChildComponent(xv_dfmImpDragger);
        removeChildComponent(xv_envDfmImpDragger);

        addAndMakeVisible(cv_wholeDragger);
        addAndMakeVisible(cv_middleDragger);
        addAndMakeVisible(cv_envSpectDragger);
        addAndMakeVisible(cv_spectSurfDragger);
    } else {
        removeChildComponent(cv_wholeDragger);
        removeChildComponent(cv_middleDragger);
        removeChildComponent(cv_envSpectDragger);
        removeChildComponent(cv_spectSurfDragger);

        addAndMakeVisible(xv_wholeDragger);
        addAndMakeVisible(xv_topBotDragger);
        addAndMakeVisible(xv_spectSurfDragger);
        addAndMakeVisible(xv_dfmImpDragger);
        addAndMakeVisible(xv_envDfmImpDragger);
    }
}

void MainPanel::switchedRenderingMode(bool shouldDoUpdate) {
    attachNextResize = true;

//	jassert(crsGL == 0);

    // needs to be resized first
    // crsGL 	= new OpenGLPanel	(repo, waveform2D);
    // f2GL 	= new OpenGLPanel	(repo, spectrum2D);
    // dfmGL	= new OpenGLPanel	(repo, guideCurvePanel);
    // e2GL 	= new OpenGLPanel	(repo, envelope2D);
    // wsGL 	= new OpenGLPanel	(repo, waveshaperUI);
    // tmGL 	= new OpenGLPanel	(repo, irModelUI);
    // f3GL	= new OpenGLPanel3D (repo, spectrum3D, spectrum3D);
    // e3GL	= new OpenGLPanel3D	(repo, envelope3D, envelope3D);
    // surfGL 	= new OpenGLPanel3D	(repo, waveform3D, waveform3D);
    //
    // wave2DZoomPanel	->panelComponentChanged(crsGL);
    // spectZoomPanel	->panelComponentChanged(f3GL);
    // envZoomPanel	->panelComponentChanged(e2GL);
    // e3dZoomPanel	->panelComponentChanged(e3GL);
    // f2dZoomPanel	->panelComponentChanged(f2GL);
    // wave3DZoomPanel	->panelComponentChanged(surfGL);
    // tubeZoomPanel	->panelComponentChanged(tmGL);
    // wsZoomPanel		->panelComponentChanged(wsGL);
    // guideCurveZoomPanel	->panelComponentChanged(dfmGL);

    wave2DGroup = PanelGroup(waveform2D, layoutPair(LayoutPair::wave2DPair), waveform2D->getOpenglPanel());
    surfGroup = PanelGroup(waveform3D, layoutPair(LayoutPair::wavePair), waveform3D->getOpenglPanel());
    spectGroup3 = PanelGroup(spectrum3D, layoutPair(LayoutPair::spectPair), spectrum3D->getOpenglPanel());
    envGroup2 = PanelGroup(envelope2D, layoutPair(LayoutPair::envPair), envelope2D->getOpenglPanel());
    wshpGroup = PanelGroup(waveshaperUI, layoutPair(LayoutPair::wshpPair), waveshaperUI->getOpenglPanel());
    irGroup = PanelGroup(irModelUI, layoutPair(LayoutPair::irmodPair), irModelUI->getOpenglPanel());
    guideCurveGroup = PanelGroup(guideCurvePanel, layoutPair(LayoutPair::guideCurvePair), guideCurvePanel->getOpenglPanel());
    spectGroup2	= PanelGroup(spectrum2D, 	spectrum2D->getZoomPanel(), spectrum2D->getOpenglPanel());
    envGroup3	= PanelGroup(envelope3D, 	envelope3D->getZoomPanel(), envelope3D->getOpenglPanel());

    for (auto group : panelGroups) {
        if (group != nullptr && group->panel != nullptr && group->panel->getInteractor() != nullptr) {
            group->panel->getInteractor()->addListener(vtxPropsPanel);
        }
    }

    attachVisibleComponents();

    spectrum3D->setUseVertices(true);
    waveform3D->setUseVertices(true);
    envelope3D->setUseVertices(true);

    spectrum3D->bakeTexturesNextRepaint();
    waveform3D->bakeTexturesNextRepaint();
    envelope3D->bakeTexturesNextRepaint();

    panelComponentsChanged();

    if (shouldDoUpdate) {
        ScopedBooleanSwitcher sbs(forceResize);

        resized();
        getObj(Updater).update(UpdateSources::SourceAll, Repaint);

        repaint();
    }
}

void MainPanel::componentVisibilityChanged() {
    info("Main component visibility changed: " << (isShowing() ? "showing" : "not showing") << "\n");

//	if(isVisible())
//	{
//		if(Util::assignAndWereDifferent(attachNextResize, false))
//		{
//			attachVisibleComponents();
//		}
//		else
//		{
        // on osx this seems to be a race condition with context addition and window repainting
//	      #ifdef SINGLE_OPENGL_THREAD
//			getObj(MasterRenderer).repaintAll();
//		  #else
//			if(getSetting(UseOpenGL))
//				repaintAll();
//	      #endif
//		}
//	}
}

void MainPanel::repaintAll() {
    for (auto group : panelGroups) {
        if (Component * c = group->panel->getComponent()) {
            if (c->isVisible()) {
                c->repaint();
            }
        }
    }
}

void MainPanel::componentPeerChanged() {
    info("Main Panel component peer changed\n");
}

void MainPanel::focusGained(FocusChangeType type) {
    info("Main panel focus gained: " << (int) type << "\n");
}

void MainPanel::componentMovedOrResized(bool wasMoved, bool wasResized) {
    info("Main panel moved or resized, repainting all\n");

  #ifdef SINGLE_OPENGL_THREAD
    if(isVisible()) {
        getObj(MasterRenderer).repaintAll();
    }
  #else
    repaintAll();
  #endif
}

void MainPanel::timerCallback(int timerId) {
    if (timerId == BoundsCheckId) {
        Panel* panels[] = {
            spectrum2D, spectrum3D, waveform3D, waveform2D, guideCurvePanel,
            irModelUI, waveshaperUI, envelope2D, envelope3D
        };

        const Desktop& desktop = Desktop::getInstance();

        for(auto panel : panels) {
            if (Component * c = panel->getComponent()) {
                if (c->isShowing()) {
                    Rectangle<int> bounds = c->getScreenBounds().reduced(5, 5);

                    if (bounds.isEmpty()) {
                        continue;
                    }

                    juce::Point<int> points[] = {
                        bounds.getTopLeft(),
                        bounds.getBottomLeft(),
                        bounds.getTopRight(),
                        bounds.getBottomRight()
                    };

                    int numCornersOverlapped = 0;
                    for (auto point : points) {
                        if (desktop.findComponentAt(point) != c) {
                            ++numCornersOverlapped;
                        }
                    }

                    if (numCornersOverlapped != panel->getNumCornersOverlapped()) {
                        panel->repaint();
                        panel->setNumCornersOverlapped(numCornersOverlapped);
                    }
                }
            }
        }

        stopTimer(BoundsCheckId);
    } else if (timerId == DelayedRepaint) {
      #ifdef JUCE_MAC
        doUpdate(SourceMorph);
      #endif

        repaintAll();
        stopTimer(DelayedRepaint);
    }
}

void MainPanel::resetTabToWaveform() {
    bottomTabs->setSelectedTab(TabWaveform);
}

void MainPanel::triggerDelayedRepaint() {
    startTimer(DelayedRepaint, 200);
}

juce::Component* MainPanel::getComponent(int which) {
    switch (which) {
        case CycleTour::TargMainBottomTabs:
            return bottomTabs;
        case CycleTour::TargMainTopTabs:
            return topTabs;
        case CycleTour::TargMidiKeyboard:
            return keyboard;
        case CycleTour::TargMainBanner:
            return bannerPanel;
        case CycleTour::TargMainDraggerUnifiedTopBottom:
            return xv_topBotDragger;
        case CycleTour::TargMainDraggerUnifiedSpectSurf:
            return xv_spectSurfDragger;
        case CycleTour::TargMainDraggerUnifiedWhole:
            return xv_wholeDragger;
        case CycleTour::TargMainDraggerUnifiedEnvDfmImp:
            return xv_envDfmImpDragger;
        case CycleTour::TargMainDraggerUnifiedDfmImp:
            return xv_dfmImpDragger;
        case CycleTour::TargMainDraggerCollapsedWhole:
            return cv_wholeDragger;
        case CycleTour::TargMainDraggerCollapsedMiddle:
            return cv_middleDragger;
        case CycleTour::TargMainDraggerCollapsedEnvSpect:
            return cv_envSpectDragger;
        case CycleTour::TargMainDraggerCollapsedSpectSurf:
            return cv_spectSurfDragger;
        case CompWaveform2DZoomH:
            return waveform2D->getZoomPanel()->getComponent(true);
        case CompWaveform2DZoomW:
            return waveform2D->getZoomPanel()->getComponent(false);
        default:
            break;
    }

    return nullptr;
}

void MainPanel::setPrimaryDimension(int view, bool performUpdate) {
    auto& morph = getObj(CycleMorphDocument);
    int oldAxis = morph.getPrimaryDimension();

    if (!morph.setPrimaryDimension(view, getObj(MorphPanel).inputOrigin())) {
        return;
    }

    if (view != Vertex::Time || oldAxis != Vertex::Time) {
        toggleEnvPanel(view != Vertex::Time);
        getObj(Spectrum3D).changedToOrFromTimeDimension();
    }

    getObj(WaveformInter3D).primaryDimensionChanged();
    getObj(SpectrumInter3D).primaryDimensionChanged();

    if (view != Vertex::Time) {
        getObj(EnvelopeInter3D).primaryDimensionChanged();
    }

    getObj(PlaybackPanel).primaryDimensionChanged();
    getObj(MorphPanel).updateHighlights();

    if (performUpdate) {
        doUpdate(SourceMorph);
    }
}


void MainPanel::envelopeVisibilityChanged() {
    getObj(CycleUpdater).envelopeVisibilityChanged();
}

void MainPanel::panelComponentsChanged() {

}
