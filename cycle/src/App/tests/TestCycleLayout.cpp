#include <algorithm>
#include <array>
#include <climits>
#include <optional>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include <App/CycleLayoutDocument.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>
#include <UI/Layout/Dragger.h>
#include <UI/Layout/PanelPair.h>
#include <UI/Panels/ZoomPanel.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../../UI/Layout/CycleLayout.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/Panels/Console.h"
#include "../../UI/Panels/DerivativePanel.h"
#include "../../UI/Panels/GeneralControls.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/Panels/OscControlPanel.h"
#include "../../UI/Panels/PlaybackPanel.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Effects/EqualizerUI.h"
#include "../../UI/Effects/IrModellerUI.h"
#include "../../UI/Effects/ReverbUI.h"
#include "../../UI/Effects/UnisonUI.h"
#include "../../UI/Effects/WaveshaperUI.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/Envelope3D.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/VertexPanels/Spectrum2D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/Widgets/MidiKeyboard.h"

namespace {

using CycleLayout::Bottom;
using CycleLayout::Envelope;
using CycleLayout::Leaf;
using CycleLayout::Pair;
using CycleLayout::Ratios;
using CycleLayout::Region;
using CycleLayout::State;
using CycleLayout::Top;
using LayoutDragger = CycleLayout::Dragger;
using RectValues = std::array<int, 4>;

struct OriginalSplit {
    Pair id;
    Region first;
    Region second;
    bool sideBySide;
    float portion;
    const char* name;
    int border = 6;
    int min1 = 0;
    int max1 = INT_MAX;
    int min2 = 0;
    int max2 = INT_MAX;
};

// Independent transcription of the pre-extraction MainPanel constructors, not the shared spec.
std::array<OriginalSplit, CycleLayout::pairCount> originalSplits(const State& state) {
    const auto& r = state.ratios;
    const Region bottom = state.bottom == Bottom::Waveform ? Pair::wave2DPair : Pair::ev_bottomRight;
    const Region top = state.top == Top::Spectrum ? Region { Leaf::spectrum2D } : Region { Pair::guideCurvePair };
    const Region envelope = state.envelope == Envelope::TwoD ? Leaf::envelope2D : Leaf::envelope3D;

    return {{
        { Pair::wave2DPair, Leaf::derivBounds, Leaf::waveform2D, false, 0.01f, "wave2Dpair", 1, 5, 5 },
        { Pair::spectPair, Leaf::spectCtrlBounds, Leaf::spectrum3D, true, 0.06f, "spectpair", 1, 64, 64 },
        { Pair::wavePair, Leaf::surfCtrlBounds, Leaf::waveform3D, true, 0.06f, "surfpair", 1, 64, 64 },
        { Pair::envPair, Leaf::envCtrlBounds, envelope, true, 0.06f, "envpair", 1, 64, 64 },
        { Pair::guideCurvePair, Leaf::guideCtrlBounds, Leaf::guideCurvePanel, true, 0.03f, "guidepair", 1, 64, 64 },
        { Pair::irmodPair, Leaf::tubeCtrlBoundsB, Leaf::irModelUI, true, 0.03f, "tubepairb", 1, 64, 64 },
        { Pair::wshpPair, Leaf::wsCtrlBounds, Leaf::waveshaperUI, false, 0.03f, "wavepair", 1, 36, 36 },
        { Pair::cv_genKeyBnr, Leaf::genBounds, Leaf::keybBounds, false, 0.4f, "cv_keymod", 6, 60, INT_MAX, 80, 82 },
        { Pair::cv_bnrOscCtrls, Pair::cv_genKeyBnr, Leaf::oscCtrlBounds, true, 0.85f, "cv_bnroscctrls", 6, 0, INT_MAX, 90, 105 },
        { Pair::cv_rttb_pair, Leaf::modBounds, Pair::cv_bnrOscCtrls, true, 0.35f, "cv_rttb_pair", 6, 250, 340 },
        { Pair::cv_menuCons, Leaf::menuBounds, Leaf::consBounds, true, 0.4f, "cv_menuCons", 6, 260, 300, 200 },
        { Pair::cv_rtt_pair, Pair::cv_menuCons, Pair::cv_rttb_pair, false, 0.14f, "cv_menuGen", 6, 24, 25 },
        { Pair::cv_middlePair, top, Leaf::cv_topTabBounds, true, 0.98f, "cv_middlepair", 2, 0, INT_MAX, 22, 22 },
        { Pair::cv_rtb_pair, Leaf::propsBounds, Pair::cv_middlePair, true, 0.22f, "cv_rtb_pair", 6, 200, 250 },
        { Pair::cv_rt_pair, Pair::cv_rtt_pair, Pair::cv_rtb_pair, false, 0.3f, "cv_rt_pair", 6, 200, 220 },
        { Pair::cv_bottomPair, bottom, Leaf::cv_botTabBounds, true, 0.98f, "cv_bottompair", 2, 0, INT_MAX, 22, 22 },
        { Pair::cv_right, Pair::cv_rt_pair, Pair::cv_bottomPair, false, r.cv_middlePortion, "cv_right", 6, 400, INT_MAX, 240 },
        { Pair::cv_spectSurf, Pair::spectPair, Pair::wavePair, false, r.cv_spectSurfPortion, "cv_f3dSurf", 9, 190, INT_MAX, 190 },
        { Pair::cv_leftTriple, Pair::cv_spectSurf, Pair::envPair, false, r.cv_surfEnvPortion, "cv_leftTriple", 9, 360, INT_MAX, 150 },
        { Pair::cv_playbackLeft, Leaf::playbackBounds, Pair::cv_leftTriple, false, 0.02f, "cv_playbackLeft", 6, 24, INT_MAX, 28 },
        { Pair::cv_whole, Pair::cv_playbackLeft, Pair::cv_right, true, r.cv_wholePortion, "cv_whole", 9, 250, 800, 650 },
        { Pair::ev_reverbUni, Leaf::reverbBounds, Leaf::unisonBounds, true, 0.47f, "ev_reverbUni" },
        { Pair::ev_delayEQ, Leaf::delayBounds, Leaf::eqBounds, true, 0.47f, "ev_delayEQ" },
        { Pair::ev_paramFX, Pair::ev_reverbUni, Pair::ev_delayEQ, false, 0.5f, "ev_paramfx" },
        { Pair::ev_tubeParamFX, Pair::ev_paramFX, Pair::irmodPair, false, 0.3f, "ev_tubeparamfx", 6, 104, 124 },
        { Pair::ev_bottomRight, Pair::wshpPair, Pair::ev_tubeParamFX, true, 0.35f, "ev_bottomright" },
        { Pair::xv_ctrl_key, Leaf::genBounds, Leaf::keybBounds, false, 0.4f, "xv_ctrl_key", 6, 60, INT_MAX, 80, 82 },
        { Pair::xv_dfrm_imp, Pair::guideCurvePair, Pair::irmodPair, true, r.xv_dfrmImpPortion, "xv_dfrm_imp", 7 },
        { Pair::xv_envDfmImp, Pair::envPair, Pair::xv_dfrm_imp, true, r.xv_envDfmImpPortion, "xv_brws_dfm_imp", 7 },
        { Pair::xv_TRTRBR_pair, Pair::xv_ctrl_key, Leaf::oscCtrlBounds, true, 0.85f, "xv_trtrbr_pair", 6, 0, INT_MAX, 100, 105 },
        { Pair::xv_TRTRB_pair, Leaf::modBounds, Pair::xv_TRTRBR_pair, true, 0.4f, "xv_trtrb_pair", 6, 210, 370 },
        { Pair::xv_TRTR_pair, Pair::cv_menuCons, Pair::xv_TRTRB_pair, false, 0.14f, "xv_trtr_pair", 6, 24, 25, 110 },
        { Pair::xv_FX_pair_1, Leaf::unisonBounds, Leaf::eqBounds, false, 0.5f, "xv_unison_eq" },
        { Pair::xv_FX_Pair_2, Leaf::reverbBounds, Leaf::delayBounds, false, 0.5f, "xv_reverb_dly" },
        { Pair::xv_FX_pair_A, Pair::xv_FX_pair_1, Pair::xv_FX_Pair_2, false, 0.5f, "xv_fx_pair_a" },
        { Pair::xv_TRBR_pair, Pair::xv_FX_pair_A, Pair::wshpPair, false, 0.5f, "xv_trbr_pair", 7 },
        { Pair::xv_TRBL_pair, Leaf::spectrum2D, Pair::wave2DPair, false, 0.47f, "xv_trbl_pair" },
        { Pair::xv_TRT_pair, Leaf::propsBounds, Pair::xv_TRTR_pair, true, 0.20f, "xv_trt_pair", 6, 180, 220 },
        { Pair::xv_TRB_pair, Pair::xv_TRBL_pair, Pair::xv_TRBR_pair, true, 0.75f, "xv_trb_pair", 6, 0, INT_MAX, 255, 450 },
        { Pair::xv_TR_pair, Pair::xv_TRT_pair, Pair::xv_TRB_pair, false, 0.25f, "xv_tr_pair", 6, 180, 300 },
        { Pair::xv_spectSurf, Pair::spectPair, Pair::wavePair, false, r.xv_spectSurfPortion, "xv_spectSurf", 9 },
        { Pair::xv_playbackLeft, Leaf::playbackBounds, Pair::xv_spectSurf, false, 0.02f, "xv_playbackLeft", 6, 24, INT_MAX, 28 },
        { Pair::xv_topPair, Pair::xv_playbackLeft, Pair::xv_TR_pair, true, r.xv_wholePortion, "xv_top_pair", 9, 360, 720 },
        { Pair::xv_whole, Pair::xv_topPair, Pair::xv_envDfmImp, false, r.xv_topBttmPortion, "xv_whole", 9, 0, INT_MAX, 165, 350 }
    }};
}

struct DraggerBinding {
    Pair pair;
    LayoutDragger id;
    int tourTarget;
    float Ratios::* ratio;
};

constexpr DraggerBinding draggers[] {
    { Pair::cv_whole, LayoutDragger::cv_wholeDragger, CycleTour::TargMainDraggerCollapsedWhole, &Ratios::cv_wholePortion },
    { Pair::cv_right, LayoutDragger::cv_middleDragger, CycleTour::TargMainDraggerCollapsedMiddle, &Ratios::cv_middlePortion },
    { Pair::cv_leftTriple, LayoutDragger::cv_envSpectDragger, CycleTour::TargMainDraggerCollapsedEnvSpect, &Ratios::cv_surfEnvPortion },
    { Pair::cv_spectSurf, LayoutDragger::cv_spectSurfDragger, CycleTour::TargMainDraggerCollapsedSpectSurf, &Ratios::cv_spectSurfPortion },
    { Pair::xv_topPair, LayoutDragger::xv_wholeDragger, CycleTour::TargMainDraggerUnifiedWhole, &Ratios::xv_wholePortion },
    { Pair::xv_whole, LayoutDragger::xv_topBotDragger, CycleTour::TargMainDraggerUnifiedTopBottom, &Ratios::xv_topBttmPortion },
    { Pair::xv_spectSurf, LayoutDragger::xv_spectSurfDragger, CycleTour::TargMainDraggerUnifiedSpectSurf, &Ratios::xv_spectSurfPortion },
    { Pair::xv_envDfmImp, LayoutDragger::xv_envDfmImpDragger, CycleTour::TargMainDraggerUnifiedEnvDfmImp, &Ratios::xv_envDfmImpPortion },
    { Pair::xv_dfrm_imp, LayoutDragger::xv_dfmImpDragger, CycleTour::TargMainDraggerUnifiedDfmImp, &Ratios::xv_dfrmImpPortion }
};

struct OriginalChildren {
    RectValues first;
    RectValues second;
    RectValues dragger;
};

// Keep the original separate horizontal/vertical arithmetic independent of PanelSplitGeometry.
OriginalChildren originalBounds(const OriginalSplit& split, const RectValues& bounds) {
    const int x = bounds[0];
    const int y = bounds[1];
    const int width = bounds[2];
    const int height = bounds[3];
    if (split.sideBySide) {
        int firstWidth = juce::roundToInt((width - split.border) * split.portion);
        int secondWidth = juce::roundToInt((width - split.border) * (1 - split.portion));
        if (split.min1 > firstWidth) {
            firstWidth = split.min1;
            secondWidth = (width - split.border) - firstWidth;
        } else if (split.min2 > secondWidth) {
            secondWidth = split.min2;
            firstWidth = (width - split.border) - secondWidth;
        }
        if (split.max1 < firstWidth) {
            firstWidth = split.max1;
            secondWidth = (width - split.border) - firstWidth;
        } else if (split.max2 < secondWidth) {
            secondWidth = split.max2;
            firstWidth = (width - split.border) - secondWidth;
        }
        return {
            { x, y, firstWidth, height },
            { x + firstWidth + split.border, y, secondWidth, height },
            { x + firstWidth, y - 2, split.border + 2, height + 4 }
        };
    }

    int firstHeight = juce::roundToInt((height - split.border) * split.portion);
    int secondHeight = juce::roundToInt((height - split.border) * (1 - split.portion));
    if (split.min1 > firstHeight) {
        firstHeight = split.min1;
        secondHeight = (height - split.border) - firstHeight;
    } else if (split.min2 > secondHeight) {
        secondHeight = split.min2;
        firstHeight = (height - split.border) - secondHeight;
    }
    if (split.max1 < firstHeight) {
        firstHeight = split.max1;
        secondHeight = (height - split.border) - firstHeight;
    } else if (split.max2 < secondHeight) {
        secondHeight = split.max2;
        firstHeight = (height - split.border) - secondHeight;
    }
    return {
        { x, y, width, firstHeight },
        { x, y + firstHeight + split.border, width, secondHeight },
        { x - 2, y + firstHeight, width + 4, split.border }
    };
}

struct OriginalLayout {
    std::array<std::optional<RectValues>, CycleLayout::leafCount> leaves;
    std::array<std::optional<RectValues>, CycleLayout::pairCount> pairs;
    std::array<std::optional<RectValues>, CycleLayout::draggerCount> draggerBounds;
};

void originalPlace(
        Region region, const RectValues& bounds,
        const std::array<OriginalSplit, CycleLayout::pairCount>& splits,
        OriginalLayout& result) {
    if (const auto* leaf = std::get_if<Leaf>(&region)) {
        result.leaves[static_cast<std::size_t>(*leaf)] = bounds;
        return;
    }

    const auto id = std::get<Pair>(region);
    const auto& split = splits[static_cast<std::size_t>(id)];
    result.pairs[static_cast<std::size_t>(id)] = bounds;
    const auto children = originalBounds(split, bounds);
    for (const auto& dragger : draggers) {
        if (dragger.pair == id) {
            result.draggerBounds[static_cast<std::size_t>(dragger.id)] = children.dragger;
        }
    }
    originalPlace(split.first, children.first, splits, result);
    originalPlace(split.second, children.second, splits, result);
}

OriginalLayout originalLayout(int width, int height, const State& state) {
    OriginalLayout result {};
    if (width != 0) {
        const auto root = height - 4 < 720 ? Pair::cv_whole : Pair::xv_whole;
        originalPlace(root, { 2, 2, width - 4, height - 4 }, originalSplits(state), result);
    }
    return result;
}

RectValues values(const CycleLayout::Rect& bounds) {
    return { bounds.x, bounds.y, bounds.width, bounds.height };
}

template<std::size_t count>
void requirePlacements(
        const std::array<std::optional<CycleLayout::Rect>, count>& actual,
        const std::array<std::optional<RectValues>, count>& expected) {
    for (std::size_t index = 0; index < count; ++index) {
        CAPTURE(index);
        REQUIRE(actual[index].has_value() == expected[index].has_value());
        if (expected[index]) {
            REQUIRE(values(*actual[index]) == *expected[index]);
        }
    }
}

void requireSpecifications(const State& state) {
    for (const auto& reference : originalSplits(state)) {
        CAPTURE(reference.name);
        const auto split = CycleLayout::specification(reference.id, state);
        REQUIRE(split.id == reference.id);
        REQUIRE(std::string(split.name) == std::string(reference.name));
        REQUIRE(split.first == reference.first);
        REQUIRE(split.second == reference.second);
        REQUIRE(split.sideBySide == reference.sideBySide);
        REQUIRE(split.portion == reference.portion);
        REQUIRE(split.border == reference.border);
        REQUIRE(split.constraints.minFirst == reference.min1);
        REQUIRE(split.constraints.maxFirst == reference.max1);
        REQUIRE(split.constraints.minSecond == reference.min2);
        REQUIRE(split.constraints.maxSecond == reference.max2);
        const auto index = static_cast<std::size_t>(reference.id);
        const auto group = index < 7 ? CycleLayout::Group::Reusable : index < 21 ? CycleLayout::Group::Collapsed :
                           index < 26 ? CycleLayout::Group::Effects : CycleLayout::Group::Unified;
        REQUIRE(split.group == group);
        LayoutDragger expectedDragger = LayoutDragger::Count;
        for (const auto& dragger : draggers) {
            if (dragger.pair == reference.id) {
                expectedDragger = dragger.id;
            }
        }
        REQUIRE(split.dragger == expectedDragger);
    }
}

void requireComponentBounds(juce::Component& component, const CycleLayout::Rect& bounds) {
    const juce::Rectangle<int> expected(bounds.x, bounds.y, std::max(0, bounds.width), std::max(0, bounds.height));
    REQUIRE(component.getBounds() == expected);
}

void requireMainPanelBounds(
        SingletonRepo& repo, MainPanel& main, const CycleLayout::Evaluation& expected, const State& state) {
    struct PanelLeaf {
        Leaf id;
        juce::Component* component;
    };
    const PanelLeaf leaves[] {
        { Leaf::derivBounds, &repo.get<DerivativePanel>("DerivativePanel") },
        { Leaf::waveform2D, repo.get<Waveform2D>("Waveform2D").getZoomPanel() },
        { Leaf::spectCtrlBounds, repo.get<Spectrum3D>("Spectrum3D").getControlsComponent() },
        { Leaf::spectrum3D, repo.get<Spectrum3D>("Spectrum3D").getZoomPanel() },
        { Leaf::surfCtrlBounds, repo.get<Waveform3D>("Waveform3D").getControlsComponent() },
        { Leaf::waveform3D, repo.get<Waveform3D>("Waveform3D").getZoomPanel() },
        { Leaf::envCtrlBounds, repo.get<Envelope2D>("Envelope2D").getControlsComponent() },
        { Leaf::envelope2D, repo.get<Envelope2D>("Envelope2D").getZoomPanel() },
        { Leaf::envelope3D, repo.get<Envelope3D>("Envelope3D").getZoomPanel() },
        { Leaf::guideCtrlBounds, repo.get<GuideCurvePanel>("GuideCurvePanel").getControlsComponent() },
        { Leaf::guideCurvePanel, repo.get<GuideCurvePanel>("GuideCurvePanel").getZoomPanel() },
        { Leaf::tubeCtrlBoundsB, repo.get<IrModellerUI>("IrModellerUI").getControlsComponent() },
        { Leaf::irModelUI, repo.get<IrModellerUI>("IrModellerUI").getZoomPanel() },
        { Leaf::wsCtrlBounds, repo.get<WaveshaperUI>("WaveshaperUI").getControlsPanel() },
        { Leaf::waveshaperUI, repo.get<WaveshaperUI>("WaveshaperUI").getZoomPanel() },
        { Leaf::genBounds, &repo.get<GeneralControls>("GeneralControls") },
        { Leaf::keybBounds, &repo.get<MidiKeyboard>("MidiKeyboard") },
        { Leaf::oscCtrlBounds, &repo.get<OscControlPanel>("OscControlPanel") },
        { Leaf::modBounds, &repo.get<MorphPanel>("MorphPanel") },
        { Leaf::consBounds, &repo.get<Console>("Console") },
        { Leaf::spectrum2D, repo.get<Spectrum2D>("Spectrum2D").getZoomPanel() },
        { Leaf::cv_topTabBounds, main.getComponent(CycleTour::TargMainTopTabs) },
        { Leaf::propsBounds, &repo.get<VertexPropertiesPanel>("VertexPropertiesPanel") },
        { Leaf::cv_botTabBounds, main.getComponent(CycleTour::TargMainBottomTabs) },
        { Leaf::playbackBounds, &repo.get<PlaybackPanel>("PlaybackPanel") },
        { Leaf::unisonBounds, &repo.get<UnisonUI>("UnisonUI") },
        { Leaf::eqBounds, &repo.get<EqualizerUI>("EqualizerUI") },
        { Leaf::reverbBounds, &repo.get<ReverbUI>("ReverbUI") },
        { Leaf::delayBounds, &repo.get<DelayUI>("DelayUI") }
    };
    for (const auto& leaf : leaves) {
        const auto& bounds = expected.leaves[static_cast<std::size_t>(leaf.id)];
        if (bounds) {
            CAPTURE(static_cast<int>(leaf.id));
            REQUIRE(leaf.component != nullptr);
            requireComponentBounds(*leaf.component, *bounds);
        }
    }
    const auto& menuBounds = expected.leaves[static_cast<std::size_t>(Leaf::menuBounds)];
    REQUIRE(menuBounds.has_value());
    bool foundMenu = false;
    for (int index = 0; index < main.getNumChildComponents(); ++index) {
        if (auto* menu = dynamic_cast<juce::MenuBarComponent*>(main.getChildComponent(index))) {
            requireComponentBounds(*menu, *menuBounds);
            foundMenu = true;
        }
    }
    REQUIRE(foundMenu);

    for (const auto& binding : draggers) {
        const auto& bounds = expected.draggers[static_cast<std::size_t>(binding.id)];
        if (bounds) {
            CAPTURE(binding.tourTarget);
            auto* dragger = dynamic_cast<Dragger*>(main.getComponent(binding.tourTarget));
            REQUIRE(dragger != nullptr);
            requireComponentBounds(*dragger, *bounds);
            auto* pair = dragger->getPair();
            const RectValues pairBounds { pair->getX(), pair->getY(), pair->getWidth(), pair->getHeight() };
            const auto& expectedPair = expected.pairs[static_cast<std::size_t>(binding.pair)];
            REQUIRE(expectedPair.has_value());
            REQUIRE(pairBounds == values(*expectedPair));
            REQUIRE(pair->getPortion() == state.ratios.*binding.ratio);
        }
    }
}

}

TEST_CASE("Cycle layout preserves original default ratios and the post-inset view threshold", "[cycle][layout]") {
    const Ratios defaults;
    const std::array<float, 9> actual {
        defaults.cv_wholePortion, defaults.cv_middlePortion, defaults.cv_spectSurfPortion, defaults.cv_surfEnvPortion,
        defaults.xv_wholePortion, defaults.xv_spectSurfPortion, defaults.xv_dfrmImpPortion,
        defaults.xv_topBttmPortion, defaults.xv_envDfmImpPortion
    };
    const std::array<float, 9> original { 0.36f, 0.60f, 0.5f, 0.75f, 0.3f, 0.5f, 0.45f, 0.84f, 0.4f };
    REQUIRE(actual == original);

    const auto collapsed = CycleLayout::frame(1100, 723);
    REQUIRE(collapsed.view == CycleLayout::View::Collapsed);
    REQUIRE(collapsed.root == Pair::cv_whole);
    REQUIRE(values(collapsed.bounds) == RectValues { 2, 2, 1096, 719 });

    const auto unified = CycleLayout::frame(1100, 724);
    REQUIRE(unified.view == CycleLayout::View::Unified);
    REQUIRE(unified.root == Pair::xv_whole);
    REQUIRE(values(unified.bounds) == RectValues { 2, 2, 1096, 720 });
    REQUIRE(CycleLayout::frame(1100, 720).view == CycleLayout::View::Collapsed);
}

TEST_CASE("Cycle layout matches independent original composition and rectangles", "[cycle][layout]") {
    const Ratios ratios[] {
        {},
        { 0.3125f, 0.57f, 0.41f, 0.68f, 0.37f, 0.59f, 0.32f, 0.76f, 0.51f },
        { -0.25f, 1.25f, 0.f, 1.f, 1.25f, -0.25f, 1.f, 0.f, 0.5f },
        { 0.50000006f, 0.49999997f, 0.50000006f, 0.49999997f,
          0.50000006f, 0.49999997f, 0.50000006f, 0.49999997f, 0.50000006f }
    };
    constexpr std::array<int, 2> dimensions[] {
        { -1, -1 }, { 0, 800 }, { 1, 1 }, { 4, 4 }, { 64, 723 }, { 650, 724 },
        { 1100, 700 }, { 1100, 723 }, { 1100, 724 }, { 1280, 800 }, { 1600, 1000 },
        { 1920, 1080 }, { 3840, 2160 }, { 16'777'217, 33'554'431 }
    };

    for (const auto& saved : ratios) {
        for (const auto bottom : { Bottom::Waveform, Bottom::Effects }) {
            for (const auto top : { Top::Spectrum, Top::GuideCurves }) {
                for (const auto envelope : { Envelope::TwoD, Envelope::ThreeD }) {
                    const State state { saved, bottom, top, envelope };
                    CAPTURE(static_cast<int>(bottom), static_cast<int>(top), static_cast<int>(envelope));
                    requireSpecifications(state);

                    for (const auto& size : dimensions) {
                        CAPTURE(size[0], size[1]);
                        const auto expected = originalLayout(size[0], size[1], state);
                        const auto actual = CycleLayout::evaluate(size[0], size[1], state);
                        requirePlacements(actual.leaves, expected.leaves);
                        requirePlacements(actual.pairs, expected.pairs);
                        requirePlacements(actual.draggers, expected.draggerBounds);
                        REQUIRE_FALSE(actual.leaves[static_cast<std::size_t>(Leaf::presetPageBounds)].has_value());
                        REQUIRE_FALSE(actual.leaves[static_cast<std::size_t>(Leaf::bnrBounds)].has_value());
                    }
                }
            }
        }
    }
}

TEST_CASE("MainPanel consumes shared layout through real tabs bounds and live ratios", "[cycle][layout][integration][ui]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& main = repo.get<MainPanel>("MainPanel");
    juce::ScopedValueSetter<bool> forceResize(main.getForceResizeFlag(), true);
    main.setSize(1280, 800);
    auto* topTabs = dynamic_cast<TabbedSelector*>(main.getComponent(CycleTour::TargMainTopTabs));
    REQUIRE(topTabs != nullptr);

    struct LayoutCase {
        int width;
        int height;
        Bottom bottom;
        Top top;
        Envelope envelope;
        Ratios ratios;
    };
    const Ratios saved { 0.3125f, 0.57f, 0.41f, 0.68f, 0.37f, 0.59f, 0.32f, 0.76f, 0.51f };
    const LayoutCase cases[] {
        { 1100, 723, Bottom::Waveform, Top::Spectrum, Envelope::TwoD, {} },
        { 1100, 723, Bottom::Effects, Top::GuideCurves, Envelope::ThreeD, saved },
        { 1280, 724, Bottom::Effects, Top::Spectrum, Envelope::TwoD, saved },
        { 1280, 900, Bottom::Waveform, Top::GuideCurves, Envelope::ThreeD, {} },
        { 1280, 723, Bottom::Effects, Top::GuideCurves, Envelope::TwoD, {} },
        { 1100, 724, Bottom::Waveform, Top::Spectrum, Envelope::ThreeD, saved }
    };

    for (const auto& test : cases) {
        CAPTURE(test.width, test.height, static_cast<int>(test.bottom), static_cast<int>(test.top), static_cast<int>(test.envelope));
        const State state { test.ratios, test.bottom, test.top, test.envelope };
        for (const auto& binding : draggers) {
            auto* dragger = dynamic_cast<Dragger*>(main.getComponent(binding.tourTarget));
            REQUIRE(dragger != nullptr);
            repo.get<CycleLayoutDocument>("CycleLayoutDocument").setPortion(binding.id, state.ratios.*binding.ratio);
        }
        main.triggerTabClick(test.bottom == Bottom::Waveform ? MainPanel::TabWaveform : MainPanel::TabEffects);
        topTabs->selectTab(test.top == Top::Spectrum ? MainPanel::TabSpectrum : MainPanel::TabGuideCurves);
        main.toggleEnvPanel(test.envelope == Envelope::ThreeD);

        if (main.getWidth() == test.width && main.getHeight() == test.height) {
            main.resized();
        } else {
            main.setSize(test.width, test.height);
        }

        const auto actual = CycleLayout::evaluate(test.width, test.height, state);
        requireMainPanelBounds(repo, main, actual, state);
    }
}
