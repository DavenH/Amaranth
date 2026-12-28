#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/Delay.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/IConsole.h>
#include <UI/Panels/GLPanelRenderer.h>
#include <UI/Panels/Texture.h>
#include <UI/Widgets/Knob.h>
#include <Util/LogRegions.h>

#include "Support/CycleTestHarness.h"
#include "Support/OriginalTimeDepthLines.h"
#include "../CycleMeshLibraryConfig.h"
#include "../CycleTour.h"
#include "../GraphicProductsSource.h"
#include "../SpectrumGraphicSource.h"
#include "../../Inter/SpectrumInter2D.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/Panels/PlaybackPanel.h"
#include "../../UI/VertexPanels/Spectrum2D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VisualDsp.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

#include "Support/OriginalSpectrumTrace.h"

namespace {
using namespace OriginalSpectrumTrace;
}

TEST_CASE("Original Spectrum hover retains processed harmonic readouts and paint across Magnitude Phase and leave",
          "[cycle][original-spectrum-hover][presentation][console]") {
    Fixture fixture;
    int previousHarmonic = fixture.interactor.getClosestHarmonic();
    for (const bool magnitude : { true, false }) {
        fixture.mode(magnitude);
        REQUIRE(fixture.interactor.getClosestHarmonic() == previousHarmonic);
        const auto work = fixture.counts();
        const auto publication = fixture.products.publication().columns;
        const auto copies = fixture.products.counts().copiedSamples;
        const juce::String prefix = magnitude ? "magnitude" : "phase";
        int firstHarmonic = -1;
        for (const int position : { 0, 1 }) {
            const float phase = position == 0 ? 0.08f : 0.42f;
            const juce::Point<int> pixel(juce::roundToInt(fixture.panel.sx(phase)),
                                        juce::roundToInt(fixture.panel.sy(position == 0 ? 0.55f : 0.35f)));
            if (position == 0) {
                fixture.interactor.mouseEnter(pointer(*fixture.canvas, pixel));
                REQUIRE(fixture.console.keys == "a, del");
                REQUIRE(fixture.console.usage.left);
                REQUIRE(fixture.console.usage.right);
                REQUIRE(fixture.console.usage.scroll);
                REQUIRE(fixture.console.usage.middle);
            }
            const auto writes = fixture.console.writes;
            fixture.interactor.mouseMove(pointer(*fixture.canvas, pixel));
            REQUIRE(fixture.console.writes == writes + 1);
            previousHarmonic = fixture.interactor.getClosestHarmonic();
            REQUIRE(previousHarmonic >= 0);
            REQUIRE(fixture.console.message.startsWith("#" + juce::String(previousHarmonic + 1) + " ("));
            REQUIRE(fixture.console.message.contains("Hz), "));
            REQUIRE(fixture.console.message.endsWith(magnitude ? juce::String("dB") : juce::String(L"\u03c0")));
            fixture.refreshPresentation();
            REQUIRE(fixture.state().mouseOver);
            REQUIRE(fixture.state().closestHarmonic == previousHarmonic);
            REQUIRE(fixture.frame().beforeTail.size() >= 3);
            REQUIRE(std::holds_alternative<Presentation::Fill>(fixture.frame().beforeTail[0]));
            REQUIRE(std::holds_alternative<Presentation::Line>(fixture.frame().beforeTail[1]));
            REQUIRE(std::holds_alternative<Presentation::Line>(fixture.frame().beforeTail[2]));
            const auto& fill = std::get<Presentation::Fill>(fixture.frame().beforeTail[0]);
            REQUIRE(fill.first == Color(0.3f, 0.4f, 0.7f, 0.15f));
            REQUIRE(fill.second == Color(0.3f, 0.4f, 0.7f, 0.3f));
            REQUIRE(std::get<Presentation::Line>(fixture.frame().beforeTail[1]).first == Color(0.3f, 0.4f, 0.8f, 0.5f));
            evidence(fixture, prefix + "-position" + juce::String(position + 1));
            if (position == 0) {
                firstHarmonic = previousHarmonic;
            } else {
                REQUIRE(previousHarmonic != firstHarmonic);
            }
        }
        const auto message = fixture.console.message;
        const auto writes = fixture.console.writes;
        const auto painted = fixture.frame().beforeTail.size();
        fixture.interactor.mouseExit(pointer(*fixture.canvas, { -1, -1 }));
        fixture.refreshPresentation();
        REQUIRE_FALSE(fixture.state().mouseOver);
        REQUIRE(fixture.interactor.getClosestHarmonic() == previousHarmonic);
        REQUIRE(fixture.console.message == message);
        REQUIRE(fixture.console.writes == writes);
        REQUIRE(fixture.frame().beforeTail.size() + 3 == painted);
        evidence(fixture, prefix + "-leave");
        REQUIRE(fixture.counts() == work);
        REQUIRE(fixture.products.publication().columns == publication);
        REQUIRE(fixture.products.counts().copiedSamples == copies);
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().canUndo());
    }
}

TEST_CASE("Original Spectrum authored display submits actual rails points and selected frames in both domains",
          "[cycle][original-spectrum-authored][presentation]") {
    Fixture fixture;
    AuthoredRecorder recorder;
    auto* previous = fixture.panel.getPanelRenderer();
    struct RestoreRenderer {
        Panel& panel;
        PanelRenderer* previous;
        ~RestoreRenderer() { panel.setPanelRenderer(previous); }
    } restore { fixture.panel, previous };
    fixture.panel.setPanelRenderer(&recorder);
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    fixture.repo.get<SpectRasterizer>("SpectRasterizer").setNoiseSeed(713);
    fixture.repo.get<PhaseRasterizer>("PhaseRasterizer").setNoiseSeed(713);
    for (const bool magnitude : { true, false }) {
        CAPTURE(magnitude);
        fixture.mode(magnitude);
        const juce::Point<int> pixel(juce::roundToInt(fixture.panel.sx(0.08f)),
                                    juce::roundToInt(fixture.panel.sy(0.55f)));
        fixture.interactor.mouseEnter(pointer(*fixture.canvas, pixel));
        fixture.interactor.mouseMove(pointer(*fixture.canvas, pixel));
        REQUIRE(fixture.interactor.state.currentVertex != nullptr);
        // Seed real storage selection for the original selected-point painter.
        // This is display evidence, not a characterization of click selection.
        fixture.interactor.getSelected().push_back(fixture.interactor.state.currentVertex);
        fixture.interactor.setMovingVertsFromSelected();
        REQUIRE_FALSE(fixture.interactor.getSelectedMovingVerts().empty());
        REQUIRE_FALSE(fixture.panel.*member(CyclicLines {}));
        REQUIRE(fixture.panel.*member(AlwaysDepth {}));
        REQUIRE(fixture.panel.*member(GuideApplicable {}));
        REQUIRE(fixture.panel.isSpeedApplicable());
        const auto snapshot = fixture.interactor.rasterizerSnapshot();
        REQUIRE_FALSE(snapshot.intercepts().empty());
        REQUIRE_FALSE(snapshot.colorPoints().empty());
        const auto work = fixture.counts();
        const auto before = MeshOperationDiagnostics::counts();
        recorder.commands.clear();
        std::array<int, 5> passEnds {};
        {
            const juce::ScopedLock audio(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
            const juce::ScopedLock calculation(fixture.repo.get<VisualDsp>("VisualDsp").getCalculationLock());
            const GuideCurveProvider::ScopedAccess access(fixture.repo.getGuideCurveProviderPtr());
            fixture.panel.updateVertexSizes();
            fixture.panel.drawInterceptLines();
            passEnds[0] = int(recorder.commands.size());
            fixture.panel.drawDepthLinesAndVerts();
            passEnds[1] = int(recorder.commands.size());
            fixture.panel.drawInterceptsAndHighlightClosest();
            passEnds[2] = int(recorder.commands.size());
            fixture.panel.drawViewableVerts();
            passEnds[3] = int(recorder.commands.size());
            fixture.panel.highlightSelectedVerts();
            passEnds[4] = int(recorder.commands.size());
        }
        REQUIRE(passEnds[0] == 1);
        REQUIRE(passEnds[1] > passEnds[0]);
        REQUIRE(passEnds[2] == passEnds[1] + 3);
        REQUIRE(recorder.commands[static_cast<std::size_t>(passEnds[1])].first == Color(1.f, 0.8f, 0.f));
        REQUIRE(passEnds[4] == passEnds[3] + 1);
        REQUIRE(recorder.commands.back().first == Color(0.8f, 0.f, 0.55f));
        REQUIRE(fixture.counts() == work);
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.vertexCopies == before.vertexCopies);
        const auto retained = fixture.interactor.rasterizerSnapshot();
        REQUIRE(&retained.intercepts() == &snapshot.intercepts());
        REQUIRE(retained.waveX().get() == snapshot.waveX().get());
        REQUIRE(retained.waveY().get() == snapshot.waveY().get());
        authoredEvidence(fixture, magnitude ? "magnitude-display" : "phase-display", recorder, passEnds);
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().canUndo());
        fixture.interactor.mouseExit(pointer(*fixture.canvas, { -1, -1 }));
    }
}

TEST_CASE("Original Spectrum real selection retains fallback cached hover and Shift callback phases",
          "[cycle][original-spectrum-selection][selection]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool magnitude : { true, false }) {
        CAPTURE(magnitude);
        // Updateable has no listener removal; its observer must outlive the repo.
        Updates opposite;
        Fixture fixture;
        SelectionTexture texture(fixture.panel);
        auto& settings = fixture.repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = 0;
        for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
            settings.getGlobalSetting(key) = 1;
        }
        fixture.repo.get<SpectRasterizer>("SpectRasterizer").setNoiseSeed(713);
        fixture.repo.get<PhaseRasterizer>("PhaseRasterizer").setNoiseSeed(713);
        fixture.mode(magnitude);
        fixture.interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
        SelectionObserver observer(fixture);
        const auto baseline = fixture.counts();
        const auto originalValues = selectionValues(fixture);
        const juce::String prefix = magnitude ? "magnitude-selection" : "phase-selection";
        const auto first = selectionPixel(fixture, 0.08f, 0.97f);
        const auto second = selectionPixel(fixture, 0.42f, 0.97f);
        const auto fallback = selectionPixel(fixture, 0.74f, 0.97f);
        const int left = juce::ModifierKeys::leftButtonModifier;
        const int shift = juce::ModifierKeys::shiftModifier;
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-before", 0);

        REQUIRE(fixture.interactor.state.currentVertex == nullptr);
        fixture.interactor.mouseDown(selectionPointer(fixture, fallback, left));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE(fixture.interactor.getSelected().size() == 1);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-fallback-down-sync", 2, fallback, left);
        fixture.interactor.mouseUp(selectionPointer(fixture, fallback, 0));
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-fallback-up-sync", 3, fallback);
        settleSelection(fixture);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-fallback-up-ui", 4);
        fixture.interactor.clearSelectedAndCurrent();
        settleSelection(fixture);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-cleared-ui", 4);

        fixture.interactor.mouseMove(selectionPointer(fixture, first, 0));
        auto* cached = fixture.interactor.state.currentVertex;
        REQUIRE(cached != nullptr);
        REQUIRE_FALSE(fixture.interactor.state.mouseFlags[PanelState::WithinReshapeThresh]);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-hover-first", 1, first);
        // C1 selects its cached current vertex before its trailing locate at the
        // different physical down position. No private state is seeded here.
        fixture.interactor.mouseDown(selectionPointer(fixture, second, left));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE(fixture.interactor.getSelected().size() == 1);
        REQUIRE(fixture.interactor.getSelected().front() == cached);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-cached-down-sync", 2, second, left);
        fixture.interactor.mouseUp(selectionPointer(fixture, second, 0));
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-cached-up-sync", 3, second);
        settleSelection(fixture);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-cached-up-ui", 4);

        fixture.interactor.mouseMove(selectionPointer(fixture, second, 0));
        auto* added = fixture.interactor.state.currentVertex;
        REQUIRE(added != nullptr);
        REQUIRE(added != cached);
        REQUIRE_FALSE(fixture.interactor.state.mouseFlags[PanelState::WithinReshapeThresh]);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-hover-second", 1, second);
        fixture.interactor.mouseDown(selectionPointer(fixture, second, left | shift));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE(fixture.interactor.getSelected().size() == 2);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-shift-add-down-sync", 2, second, left | shift);
        fixture.interactor.mouseUp(selectionPointer(fixture, second, shift));
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-shift-add-up-sync", 3, second, shift);
        settleSelection(fixture);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-shift-add-up-ui", 4);

        fixture.interactor.mouseMove(selectionPointer(fixture, second, shift));
        REQUIRE(fixture.interactor.state.values[PanelState::HighlitCorner] < 0);
        fixture.interactor.mouseDown(selectionPointer(fixture, second, left | shift));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE(fixture.interactor.getSelected().size() == 1);
        REQUIRE(fixture.interactor.getSelected().front() == cached);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-shift-remove-down-sync", 2, second, left | shift);
        fixture.interactor.mouseUp(selectionPointer(fixture, second, shift));
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-shift-remove-up-sync", 3, second, shift);
        settleSelection(fixture);
        selectionEvidence(fixture, observer, opposite, baseline, prefix + "-shift-remove-up-ui", 4);
        REQUIRE(selectionValues(fixture) == originalValues);
        REQUIRE(fixture.counts() == baseline);
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().canUndo());
    }
}

TEST_CASE("Original Spectrum inspector performs two real scalar updates without replacing prior Delay undo",
          "[cycle][original-spectrum-selection][inspector]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool magnitude : { true, false }) {
        for (const bool realtime : { false, true }) {
            CAPTURE(magnitude, realtime);
            Updates opposite;
            Fixture fixture;
            SelectionTexture texture(fixture.panel);
            auto& settings = fixture.repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(key) = 1;
            }
            fixture.repo.get<SpectRasterizer>("SpectRasterizer").setNoiseSeed(713);
            fixture.repo.get<PhaseRasterizer>("PhaseRasterizer").setNoiseSeed(713);
            fixture.mode(magnitude);
            fixture.interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
            SelectionObserver observer(fixture);
            auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
            auto& feedback = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
            const double previousDelay = feedback.commandValue(CycDelay::Feedback);
            auto& delay = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
            auto* knob = delay.getKnob<juce::Slider>(CycDelay::Feedback);
            REQUIRE(knob != nullptr);
            delay.sliderDragStarted(knob);
            knob->setValue(previousDelay < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
            delay.sliderValueChanged(knob);
            delay.sliderDragEnded(knob);
            delay.handleUpdateNowIfNeeded();
            juce::Array<const juce::UndoableAction*> prior;
            watch.getUndoManager().getActionsInCurrentTransaction(prior);
            REQUIRE(prior.size() == 1);
            auto* action = const_cast<ResponsiveUndoableAction*>(
                    dynamic_cast<const ResponsiveUndoableAction*>(prior.getFirst()));
            REQUIRE(action != nullptr);
            action->handleUpdateNowIfNeeded();
            const auto prefix = juce::String(magnitude ? "magnitude" : "phase") + "-inspector-rt"
                    + juce::String(int(realtime));
            const auto pixel = selectionPixel(fixture, 0.08f, 0.97f);
            fixture.interactor.mouseMove(selectionPointer(fixture, pixel, 0));
            fixture.interactor.mouseDown(selectionPointer(fixture, pixel, juce::ModifierKeys::leftButtonModifier));
            REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
            fixture.interactor.mouseUp(selectionPointer(fixture, pixel, 0));
            settleSelection(fixture);
            auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
            REQUIRE(inspector.getCurrentInteractor() == &fixture.interactor);
            auto* slider = dynamic_cast<juce::Slider*>(inspector.getComponent(CycleTour::TargCrvSlider));
            REQUIRE(slider != nullptr);
            REQUIRE(slider->isEnabled());
            const auto baseline = fixture.counts();
            selectionEvidence(fixture, observer, opposite, baseline, prefix + "-before", 0,
                              {}, 0, Vertex::Curve, slider->getValue());
            inspector.sliderDragStarted(slider);
            selectionEvidence(fixture, observer, opposite, baseline, prefix + "-down-sync", 5);
            settleSelection(fixture);
            selectionEvidence(fixture, observer, opposite, baseline, prefix + "-down-ui", 4);
            auto previous = selectionValues(fixture);
            for (int index = 0; index < 2; ++index) {
                const double requested = index == 0 ? 0.23 : 0.67;
                slider->setValue(requested, juce::sendNotificationSync);
                REQUIRE(slider->getValue() == requested);
                const auto current = selectionValues(fixture);
                REQUIRE(current != previous);
                previous = current;
                const auto phase = prefix + "-value" + juce::String(index + 1);
                selectionEvidence(fixture, observer, opposite, baseline, phase + "-sync", 6,
                                  {}, 0, Vertex::Curve, requested);
                settleSelection(fixture);
                selectionEvidence(fixture, observer, opposite, baseline, phase + "-ui", 4,
                                  {}, 0, Vertex::Curve, requested);
            }
            inspector.sliderDragEnded(slider);
            selectionEvidence(fixture, observer, opposite, baseline, prefix + "-release-sync", 7);
            settleSelection(fixture);
            selectionEvidence(fixture, observer, opposite, baseline, prefix + "-release-ui", 4);
            juce::Array<const juce::UndoableAction*> after;
            watch.getUndoManager().getActionsInCurrentTransaction(after);
            REQUIRE(after == prior);
            const auto authored = selectionValues(fixture);
            watch.undo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            action->handleUpdateNowIfNeeded();
            settleSelection(fixture);
            REQUIRE(feedback.commandValue(CycDelay::Feedback) == previousDelay);
            REQUIRE(selectionValues(fixture) == authored);
            selectionEvidence(fixture, observer, opposite, baseline, prefix + "-prior-delay-undo-ui", 8);
        }
    }
}

TEST_CASE("Original Spectrum Red guide assignment and two gain values retain actual source and history phases",
          "[cycle][original-spectrum-guides][inspector]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool magnitude : { true, false }) {
        for (const bool realtime : { false, true }) {
            CAPTURE(magnitude, realtime);
            Updates opposite;
            Fixture fixture;
            SelectionTexture texture(fixture.panel);
            auto& library = fixture.repo.get<MeshLibrary>("MeshLibrary");
            auto& settings = fixture.repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(key) = 1;
            }
            fixture.repo.get<SpectRasterizer>("SpectRasterizer").setNoiseSeed(713);
            fixture.repo.get<PhaseRasterizer>("PhaseRasterizer").setNoiseSeed(713);
            fixture.mode(magnitude);
            fixture.interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
            SelectionObserver observer(fixture);
            auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
            auto& delayValues = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
            const double originalDelay = delayValues.commandValue(CycDelay::Feedback);
            const double editedDelay = originalDelay < 0.5 ? 0.73 : 0.21;
            auto& delay = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
            auto* feedback = delay.getKnob<juce::Slider>(CycDelay::Feedback);
            REQUIRE(feedback != nullptr);
            delay.sliderDragStarted(feedback);
            feedback->setValue(editedDelay, juce::dontSendNotification);
            delay.sliderValueChanged(feedback);
            delay.sliderDragEnded(feedback);
            delay.handleUpdateNowIfNeeded();
            juce::Array<const juce::UndoableAction*> prior;
            watch.getUndoManager().getActionsInCurrentTransaction(prior);
            REQUIRE(prior.size() == 1);
            auto* delayAction = const_cast<ResponsiveUndoableAction*>(
                    dynamic_cast<const ResponsiveUndoableAction*>(prior.getFirst()));
            REQUIRE(delayAction != nullptr);
            delayAction->handleUpdateNowIfNeeded();

            const auto pixel = selectionPixel(fixture, 0.08f, 0.97f);
            fixture.interactor.mouseMove(selectionPointer(fixture, pixel, 0));
            fixture.interactor.mouseDown(selectionPointer(fixture, pixel, juce::ModifierKeys::leftButtonModifier));
            REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
            fixture.interactor.mouseUp(selectionPointer(fixture, pixel, 0));
            settleSelection(fixture);
            auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
            inspector.setSize(219, 211);
            inspector.updateComboBoxes();
            REQUIRE(inspector.getCurrentInteractor() == &fixture.interactor);
            REQUIRE_FALSE(fixture.interactor.getSelected().empty());
            auto* selected = fixture.interactor.getSelected().front();
            REQUIRE_FALSE(selected->owners.isEmpty());
            auto* owner = selected->owners.getFirst();
            auto* box = dynamic_cast<juce::ComboBox*>(inspector.getComponent(CycleTour::TargKeyBox));
            auto* gain = dynamic_cast<Knob*>(inspector.getComponent(CycleTour::TargKeyGain));
            REQUIRE(box != nullptr);
            REQUIRE(gain != nullptr);
            REQUIRE(box->isEnabled());
            REQUIRE(gain->isEnabled());
            const int originalChannel = owner->guideCurveAt(Vertex::Red);
            const int channel = originalChannel == 0 ? 1 : 0;
            REQUIRE(library.getLayerGroup(LayerGroups::GroupGuideCurve).size() > channel);
            const auto values = selectionValues(fixture);
            const auto baseline = fixture.counts();
            const auto prefix = juce::String(magnitude ? "magnitude" : "phase") + "-guides-rt"
                    + juce::String(int(realtime));
            const auto capture = [&](const juce::String& phase, int event, double requested = 0) {
                selectionEvidence(fixture, observer, opposite, baseline, prefix + "-" + phase,
                        event, {}, 0, Vertex::Red, requested,
                        "CYCLE_SPECTRUM_GUIDES_ORIGINAL_DIR", "CYCLE_SPECTRUM_GUIDES_EVIDENCE_DIR");
                std::cout << "SpectrumGuides " << prefix << "-" << phase
                          << " box=" << box->getSelectedId() << " gain=" << gain->getValue()
                          << " ownerChannel=" << int(owner->guideCurveAt(Vertex::Red))
                          << " ownerGain=" << owner->guideCurveGainAt(Vertex::Red)
                          << " guideRows=" << box->getNumItems() << " gainEnabled=" << gain->isEnabled() << '\n';
            };
            const auto currentAction = [&]() {
                juce::Array<const juce::UndoableAction*> actions;
                watch.getUndoManager().getActionsInCurrentTransaction(actions);
                REQUIRE(actions.size() == 1);
                auto* action = const_cast<ResponsiveUndoableAction*>(
                        dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst()));
                REQUIRE(action != nullptr);
                return action;
            };
            const auto drain = [&](ResponsiveUndoableAction& action) {
                action.handleUpdateNowIfNeeded();
                inspector.cancelPendingUpdate();
                settleSelection(fixture);
            };
            capture("before", 0);
            box->setSelectedId(channel + 2, juce::sendNotificationSync);
            auto* assignment = currentAction();
            REQUIRE(assignment != delayAction);
            capture("assignment-initial-sync", 10, channel + 2);
            drain(*assignment);
            capture("assignment-initial-ui", 4, channel + 2);
            watch.undo();
            drain(*assignment);
            capture("assignment-undo-ui", 8);
            watch.redo();
            REQUIRE(owner->guideCurveAt(Vertex::Red) == channel);
            capture("assignment-redo-sync", 12, channel + 2);
            drain(*assignment);
            capture("assignment-redo-ui", 4, channel + 2);

            inspector.focusGained(&fixture.interactor);
            REQUIRE(box->getSelectedId() == channel + 2);
            REQUIRE(gain->isEnabled());
            const auto gainPointer = [&](bool down) {
                const auto position = gain->getLocalBounds().getCentre().toFloat();
                return juce::MouseEvent { juce::Desktop::getInstance().getMainMouseSource(), position,
                        juce::ModifierKeys(down ? juce::ModifierKeys::leftButtonModifier : 0),
                        1.f, 0.f, 0.f, 0.f, 0.f, gain, gain, juce::Time(1), position, juce::Time(1), 1, false };
            };
            // Undo/redo begins a fresh empty transaction while retaining the
            // assignment and Delay inverses. Gain must add no new transaction.
            juce::Array<const juce::UndoableAction*> beforeGain;
            watch.getUndoManager().getActionsInCurrentTransaction(beforeGain);
            const auto beforeGainUndo = watch.getUndoManager().getUndoDescription();
            REQUIRE(watch.getUndoManager().canUndo());
            gain->mouseDown(gainPointer(true));
            capture("gain-down-sync", 13, gain->getValue());
            settleSelection(fixture);
            capture("gain-down-ui", 4, gain->getValue());
            int update {};
            for (const double requested : { 0.27, 0.73 }) {
                gain->setValue(requested, juce::sendNotificationSync);
                REQUIRE(gain->getValue() == requested);
                const auto phase = "gain-value" + juce::String(++update);
                capture(phase + "-sync", 14, requested);
                settleSelection(fixture);
                capture(phase + "-ui", 4, requested);
            }
            gain->mouseUp(gainPointer(false));
            capture("gain-release-sync", 15, gain->getValue());
            settleSelection(fixture);
            capture("gain-release-ui", 4, gain->getValue());
            juce::Array<const juce::UndoableAction*> afterGain;
            watch.getUndoManager().getActionsInCurrentTransaction(afterGain);
            REQUIRE(afterGain == beforeGain);
            REQUIRE(watch.getUndoManager().canUndo());
            REQUIRE(watch.getUndoManager().getUndoDescription() == beforeGainUndo);
            REQUIRE(selectionValues(fixture) == values);
            const float retainedGain = owner->guideCurveGainAt(Vertex::Red);

            box->setSelectedId(1, juce::sendNotificationSync);
            auto* clear = currentAction();
            REQUIRE(clear != assignment);
            capture("none-initial-sync", 10, 1);
            drain(*clear);
            capture("none-initial-ui", 4, 1);
            watch.undo();
            drain(*clear);
            capture("none-undo-ui", 8);
            watch.redo();
            REQUIRE(owner->guideCurveAt(Vertex::Red) == -1);
            capture("none-redo-sync", 12, 1);
            drain(*clear);
            capture("none-redo-ui", 4, 1);
            watch.undo();
            drain(*clear);
            REQUIRE(owner->guideCurveAt(Vertex::Red) == channel);
            capture("none-inverse-ui", 8);
            watch.undo();
            drain(*assignment);
            REQUIRE(owner->guideCurveAt(Vertex::Red) == originalChannel);
            capture("assignment-inverse-ui", 8);
            watch.undo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            delayAction->handleUpdateNowIfNeeded();
            settleSelection(fixture);
            REQUIRE(delayValues.commandValue(CycDelay::Feedback) == originalDelay);
            REQUIRE(owner->guideCurveGainAt(Vertex::Red) == retainedGain);
            REQUIRE(selectionValues(fixture) == values);
            capture("prior-delay-inverse-ui", 8);
        }
    }
}
