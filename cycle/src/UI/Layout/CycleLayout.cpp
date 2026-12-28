#include "CycleLayout.h"

namespace CycleLayout {
namespace {

using Portion = std::variant<float, float Ratios::*>;

struct Definition {
    Pair id;
    Group group;
    const char* name;
    Region first;
    Region second;
    bool sideBySide;
    Portion portion;
    int border = mBord;
    PanelSplitGeometry::Constraints constraints {};
    Dragger dragger = Dragger::Count;
};

// Construction order is the original MainPanel order, including shared cv_menuCons in unified view.
constexpr std::array<Definition, pairCount> definitions {{
    { Pair::wave2DPair, Group::Reusable, "wave2Dpair",
      Leaf::derivBounds, Leaf::waveform2D, false, 0.01f, xsBord, { 5, 5 } },
    { Pair::spectPair, Group::Reusable, "spectpair",
      Leaf::spectCtrlBounds, Leaf::spectrum3D, true, 0.06f, xsBord, { 64, 64 } },
    { Pair::wavePair, Group::Reusable, "surfpair",
      Leaf::surfCtrlBounds, Leaf::waveform3D, true, 0.06f, xsBord, { 64, 64 } },
    { Pair::envPair, Group::Reusable, "envpair",
      Leaf::envCtrlBounds, Leaf::envelope2D, true, 0.06f, xsBord, { 64, 64 } },
    { Pair::guideCurvePair, Group::Reusable, "guidepair",
      Leaf::guideCtrlBounds, Leaf::guideCurvePanel, true, 0.03f, xsBord, { 64, 64 } },
    { Pair::irmodPair, Group::Reusable, "tubepairb",
      Leaf::tubeCtrlBoundsB, Leaf::irModelUI, true, 0.03f, xsBord, { 64, 64 } },
    { Pair::wshpPair, Group::Reusable, "wavepair",
      Leaf::wsCtrlBounds, Leaf::waveshaperUI, false, 0.03f, xsBord, { 36, 36 } },

    { Pair::cv_genKeyBnr, Group::Collapsed, "cv_keymod",
      Leaf::genBounds, Leaf::keybBounds, false, 0.4f, mBord, { 60, INT_MAX, 80, 82 } },
    { Pair::cv_bnrOscCtrls, Group::Collapsed, "cv_bnroscctrls",
      Pair::cv_genKeyBnr, Leaf::oscCtrlBounds, true, 0.85f, mBord, { 0, INT_MAX, 90, 105 } },
    { Pair::cv_rttb_pair, Group::Collapsed, "cv_rttb_pair",
      Leaf::modBounds, Pair::cv_bnrOscCtrls, true, 0.35f, mBord, { 250, 340 } },
    { Pair::cv_menuCons, Group::Collapsed, "cv_menuCons",
      Leaf::menuBounds, Leaf::consBounds, true, 0.4f, mBord, { 260, 300, 200 } },
    { Pair::cv_rtt_pair, Group::Collapsed, "cv_menuGen",
      Pair::cv_menuCons, Pair::cv_rttb_pair, false, 0.14f, mBord, { 24, 25 } },
    { Pair::cv_middlePair, Group::Collapsed, "cv_middlepair",
      Leaf::spectrum2D, Leaf::cv_topTabBounds, true, 0.98f, sBord, { 0, INT_MAX, 22, 22 } },
    { Pair::cv_rtb_pair, Group::Collapsed, "cv_rtb_pair",
      Leaf::propsBounds, Pair::cv_middlePair, true, 0.22f, mBord, { 200, 250 } },
    { Pair::cv_rt_pair, Group::Collapsed, "cv_rt_pair",
      Pair::cv_rtt_pair, Pair::cv_rtb_pair, false, 0.3f, mBord, { 200, 220 } },
    { Pair::cv_bottomPair, Group::Collapsed, "cv_bottompair",
      Pair::wave2DPair, Leaf::cv_botTabBounds, true, 0.98f, sBord, { 0, INT_MAX, 22, 22 } },
    { Pair::cv_right, Group::Collapsed, "cv_right",
      Pair::cv_rt_pair, Pair::cv_bottomPair, false, &Ratios::cv_middlePortion,
      mBord, { 400, INT_MAX, 240 }, Dragger::cv_middleDragger },
    { Pair::cv_spectSurf, Group::Collapsed, "cv_f3dSurf",
      Pair::spectPair, Pair::wavePair, false, &Ratios::cv_spectSurfPortion,
      lBord, { 190, INT_MAX, 190 }, Dragger::cv_spectSurfDragger },
    { Pair::cv_leftTriple, Group::Collapsed, "cv_leftTriple",
      Pair::cv_spectSurf, Pair::envPair, false, &Ratios::cv_surfEnvPortion,
      lBord, { 360, INT_MAX, 150 }, Dragger::cv_envSpectDragger },
    { Pair::cv_playbackLeft, Group::Collapsed, "cv_playbackLeft",
      Leaf::playbackBounds, Pair::cv_leftTriple, false, 0.02f, mBord, { 24, INT_MAX, 28 } },
    { Pair::cv_whole, Group::Collapsed, "cv_whole",
      Pair::cv_playbackLeft, Pair::cv_right, true, &Ratios::cv_wholePortion,
      lBord, { 250, 800, 650 }, Dragger::cv_wholeDragger },

    { Pair::ev_reverbUni, Group::Effects, "ev_reverbUni",
      Leaf::reverbBounds, Leaf::unisonBounds, true, 0.47f },
    { Pair::ev_delayEQ, Group::Effects, "ev_delayEQ",
      Leaf::delayBounds, Leaf::eqBounds, true, 0.47f },
    { Pair::ev_paramFX, Group::Effects, "ev_paramfx",
      Pair::ev_reverbUni, Pair::ev_delayEQ, false, 0.5f },
    { Pair::ev_tubeParamFX, Group::Effects, "ev_tubeparamfx",
      Pair::ev_paramFX, Pair::irmodPair, false, 0.3f, mBord, { 104, 124 } },
    { Pair::ev_bottomRight, Group::Effects, "ev_bottomright",
      Pair::wshpPair, Pair::ev_tubeParamFX, true, 0.35f },

    { Pair::xv_ctrl_key, Group::Unified, "xv_ctrl_key",
      Leaf::genBounds, Leaf::keybBounds, false, 0.4f, mBord, { 60, INT_MAX, 80, 82 } },
    { Pair::xv_dfrm_imp, Group::Unified, "xv_dfrm_imp",
      Pair::guideCurvePair, Pair::irmodPair, true, &Ratios::xv_dfrmImpPortion,
      mmBord, {}, Dragger::xv_dfmImpDragger },
    { Pair::xv_envDfmImp, Group::Unified, "xv_brws_dfm_imp",
      Pair::envPair, Pair::xv_dfrm_imp, true, &Ratios::xv_envDfmImpPortion,
      mmBord, {}, Dragger::xv_envDfmImpDragger },
    { Pair::xv_TRTRBR_pair, Group::Unified, "xv_trtrbr_pair",
      Pair::xv_ctrl_key, Leaf::oscCtrlBounds, true, 0.85f, mBord, { 0, INT_MAX, 100, 105 } },
    { Pair::xv_TRTRB_pair, Group::Unified, "xv_trtrb_pair",
      Leaf::modBounds, Pair::xv_TRTRBR_pair, true, 0.4f, mBord, { 210, 370 } },
    { Pair::xv_TRTR_pair, Group::Unified, "xv_trtr_pair",
      Pair::cv_menuCons, Pair::xv_TRTRB_pair, false, 0.14f, mBord, { 24, 25, 110 } },
    { Pair::xv_FX_pair_1, Group::Unified, "xv_unison_eq",
      Leaf::unisonBounds, Leaf::eqBounds, false, 0.5f },
    { Pair::xv_FX_Pair_2, Group::Unified, "xv_reverb_dly",
      Leaf::reverbBounds, Leaf::delayBounds, false, 0.5f },
    { Pair::xv_FX_pair_A, Group::Unified, "xv_fx_pair_a",
      Pair::xv_FX_pair_1, Pair::xv_FX_Pair_2, false, 0.5f },
    { Pair::xv_TRBR_pair, Group::Unified, "xv_trbr_pair",
      Pair::xv_FX_pair_A, Pair::wshpPair, false, 0.5f, mmBord },
    { Pair::xv_TRBL_pair, Group::Unified, "xv_trbl_pair",
      Leaf::spectrum2D, Pair::wave2DPair, false, 0.47f },
    { Pair::xv_TRT_pair, Group::Unified, "xv_trt_pair",
      Leaf::propsBounds, Pair::xv_TRTR_pair, true, 0.20f, mBord, { 180, 220 } },
    { Pair::xv_TRB_pair, Group::Unified, "xv_trb_pair",
      Pair::xv_TRBL_pair, Pair::xv_TRBR_pair, true, 0.75f, mBord, { 0, INT_MAX, 255, 450 } },
    { Pair::xv_TR_pair, Group::Unified, "xv_tr_pair",
      Pair::xv_TRT_pair, Pair::xv_TRB_pair, false, 0.25f, mBord, { 180, 300 } },
    { Pair::xv_spectSurf, Group::Unified, "xv_spectSurf",
      Pair::spectPair, Pair::wavePair, false, &Ratios::xv_spectSurfPortion,
      lBord, {}, Dragger::xv_spectSurfDragger },
    { Pair::xv_playbackLeft, Group::Unified, "xv_playbackLeft",
      Leaf::playbackBounds, Pair::xv_spectSurf, false, 0.02f, mBord, { 24, INT_MAX, 28 } },
    { Pair::xv_topPair, Group::Unified, "xv_top_pair",
      Pair::xv_playbackLeft, Pair::xv_TR_pair, true, &Ratios::xv_wholePortion,
      lBord, { 360, 720 }, Dragger::xv_wholeDragger },
    { Pair::xv_whole, Group::Unified, "xv_whole",
      Pair::xv_topPair, Pair::xv_envDfmImp, false, &Ratios::xv_topBttmPortion,
      lBord, { 0, INT_MAX, 165, 350 }, Dragger::xv_topBotDragger }
}};

constexpr auto draggerBindings = [] {
    std::array<DraggerBinding, draggerCount> result {};
    for (const auto& definition : definitions) {
        if (definition.dragger != Dragger::Count) {
            result[static_cast<std::size_t>(definition.dragger)] = {
                definition.id, std::get<float Ratios::*>(definition.portion)
            };
        }
    }
    return result;
}();

float portionFor(const Portion& portion, const Ratios& ratios) noexcept {
    if (const auto* fixed = std::get_if<float>(&portion)) {
        return *fixed;
    }

    return ratios.*std::get<float Ratios::*>(portion);
}

void place(Region region, const Rect& bounds, const State& state, Evaluation& result) noexcept {
    if (const auto* leaf = std::get_if<Leaf>(&region)) {
        ++result.visitedLeaves;
        result.leaves[static_cast<std::size_t>(*leaf)].emplace(bounds);
        return;
    }

    ++result.visitedPairs;
    const auto id = std::get<Pair>(region);
    const auto split = specification(id, state);
    const auto geometry = PanelSplitGeometry::splitBounds(
            bounds, split.sideBySide, split.portion, split.border, split.constraints);
    result.pairs[static_cast<std::size_t>(id)].emplace(bounds);

    if (split.dragger != Dragger::Count) {
        result.draggers[static_cast<std::size_t>(split.dragger)].emplace(geometry.dragger);
    }

    place(split.first, geometry.first, state, result);
    place(split.second, geometry.second, state, result);
}

}

Split specification(Pair id, const State& state) noexcept {
    const auto& definition = definitions[static_cast<std::size_t>(id)];
    Region first = definition.first;
    Region second = definition.second;

    switch (id) {
        case Pair::cv_bottomPair:
            first = state.bottom == Bottom::Waveform ? Pair::wave2DPair : Pair::ev_bottomRight;
            break;
        case Pair::cv_middlePair:
            first = state.top == Top::Spectrum ? Region { Leaf::spectrum2D } : Region { Pair::guideCurvePair };
            break;
        case Pair::envPair:
            second = state.envelope == Envelope::TwoD ? Leaf::envelope2D : Leaf::envelope3D;
            break;
        default:
            break;
    }

    return {
        definition.id, definition.group, definition.name, first, second, definition.sideBySide,
        portionFor(definition.portion, state.ratios), definition.border, definition.constraints, definition.dragger
    };
}

DraggerBinding draggerBinding(Dragger id) noexcept {
    return draggerBindings[static_cast<std::size_t>(id)];
}

Frame frame(int width, int height) noexcept {
    const int contentHeight = height - 4;
    const auto view = contentHeight < 720 ? View::Collapsed : View::Unified;

    return { view, view == View::Collapsed ? Pair::cv_whole : Pair::xv_whole, { 2, 2, width - 4, contentHeight } };
}

Evaluation evaluate(int width, int height, const State& state) noexcept {
    Evaluation result { frame(width, height), {}, {}, {} };
    if (width != 0) {
        place(result.frame.root, result.frame.bounds, state, result);
    }

    return result;
}

void reevaluateSubtree(Evaluation& result, Pair root, const State& state) noexcept {
    const auto& placed = result.pairs[static_cast<std::size_t>(root)];
    if (placed) {
        // place() replaces this entry, so do not pass a reference into the optional.
        const Rect bounds = *placed;
        place(root, bounds, state, result);
    }
}

}
