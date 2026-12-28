#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <variant>

#include <UI/Layout/PanelSplitGeometry.h>

namespace CycleLayout {

inline constexpr int zBord = 0;
inline constexpr int xsBord = 1;
inline constexpr int sBord = 2;
inline constexpr int mBord = 6;
inline constexpr int mmBord = 7;
inline constexpr int lBord = 9;

enum class Leaf {
    derivBounds,
    waveform2D,
    spectCtrlBounds,
    spectrum3D,
    surfCtrlBounds,
    waveform3D,
    envCtrlBounds,
    envelope2D,
    envelope3D,
    guideCtrlBounds,
    guideCurvePanel,
    tubeCtrlBoundsB,
    irModelUI,
    wsCtrlBounds,
    waveshaperUI,
    genBounds,
    keybBounds,
    oscCtrlBounds,
    modBounds,
    menuBounds,
    consBounds,
    spectrum2D,
    cv_topTabBounds,
    propsBounds,
    cv_botTabBounds,
    playbackBounds,
    unisonBounds,
    eqBounds,
    reverbBounds,
    delayBounds,
    presetPageBounds,
    bnrBounds,
    Count
};

enum class Pair {
    wave2DPair,
    spectPair,
    wavePair,
    envPair,
    guideCurvePair,
    irmodPair,
    wshpPair,
    cv_genKeyBnr,
    cv_bnrOscCtrls,
    cv_rttb_pair,
    cv_menuCons,
    cv_rtt_pair,
    cv_middlePair,
    cv_rtb_pair,
    cv_rt_pair,
    cv_bottomPair,
    cv_right,
    cv_spectSurf,
    cv_leftTriple,
    cv_playbackLeft,
    cv_whole,
    ev_reverbUni,
    ev_delayEQ,
    ev_paramFX,
    ev_tubeParamFX,
    ev_bottomRight,
    xv_ctrl_key,
    xv_dfrm_imp,
    xv_envDfmImp,
    xv_TRTRBR_pair,
    xv_TRTRB_pair,
    xv_TRTR_pair,
    xv_FX_pair_1,
    xv_FX_Pair_2,
    xv_FX_pair_A,
    xv_TRBR_pair,
    xv_TRBL_pair,
    xv_TRT_pair,
    xv_TRB_pair,
    xv_TR_pair,
    xv_spectSurf,
    xv_playbackLeft,
    xv_topPair,
    xv_whole,
    Count
};

enum class Dragger {
    cv_wholeDragger,
    cv_middleDragger,
    cv_envSpectDragger,
    cv_spectSurfDragger,
    xv_wholeDragger,
    xv_topBotDragger,
    xv_spectSurfDragger,
    xv_envDfmImpDragger,
    xv_dfmImpDragger,
    Count
};

enum class Group { Reusable, Collapsed, Effects, Unified };
enum class View { Collapsed, Unified };
enum class Bottom { Waveform, Effects };
enum class Top { Spectrum, GuideCurves };
enum class Envelope { TwoD, ThreeD };

inline constexpr std::size_t leafCount = static_cast<std::size_t>(Leaf::Count);
inline constexpr std::size_t pairCount = static_cast<std::size_t>(Pair::Count);
inline constexpr std::size_t draggerCount = static_cast<std::size_t>(Dragger::Count);

using Region = std::variant<Leaf, Pair>;
using Rect = PanelSplitGeometry::Rect;

struct Ratios {
    float cv_wholePortion = 0.36f;
    float cv_middlePortion = 0.60f;
    float cv_spectSurfPortion = 0.5f;
    float cv_surfEnvPortion = 0.75f;
    float xv_wholePortion = 0.3f;
    float xv_spectSurfPortion = 0.5f;
    float xv_dfrmImpPortion = 0.45f;
    float xv_topBttmPortion = 0.84f;
    float xv_envDfmImpPortion = 0.4f;
};

struct State {
    Ratios ratios;
    // Presets opens a modal browser; the last waveform/effects content remains selected here.
    Bottom bottom = Bottom::Waveform;
    Top top = Top::Spectrum;
    Envelope envelope = Envelope::TwoD;
};

struct Split {
    Pair id;
    Group group;
    const char* name;
    Region first;
    Region second;
    bool sideBySide;
    float portion;
    int border;
    PanelSplitGeometry::Constraints constraints;
    Dragger dragger;
};

struct DraggerBinding {
    Pair pair;
    float Ratios::* ratio;
};

struct Frame {
    View view;
    Pair root;
    Rect bounds;
};

struct Evaluation {
    Frame frame;
    // Absent entries are not visited by the active composition, not zero-sized replacements.
    std::array<std::optional<Rect>, leafCount> leaves;
    std::array<std::optional<Rect>, pairCount> pairs;
    std::array<std::optional<Rect>, draggerCount> draggers;
    // Cumulative placement work, including subsequent ratio-only subtree evaluations.
    std::size_t visitedPairs {};
    std::size_t visitedLeaves {};
};

[[nodiscard]] Split specification(Pair id, const State& state = {}) noexcept;
// Indexed metadata derived from the same definitions consumed by MainPanel.
[[nodiscard]] DraggerBinding draggerBinding(Dragger id) noexcept;
[[nodiscard]] Frame frame(int width, int height) noexcept;
// Signed bounds requests match PanelPair; leaf components retain their existing size clamping.
// A zero outer width produces no placements, matching MainPanel's resize early return.
[[nodiscard]] Evaluation evaluate(int width, int height, const State& state = {}) noexcept;
// Ratio-only updates reuse the placed root bounds; composition/outer-size changes need evaluate().
// An absent subtree is left untouched.
void reevaluateSubtree(Evaluation& result, Pair root, const State& state) noexcept;

}
