#include "InstrumentTheme.h"
#include "HeadingFont.h"

namespace Amaranth {

using namespace juce;

InstrumentTheme::InstrumentTheme(bool light) :
        mesa(light) {
    auto pair = [light](uint32 dark, uint32 pale) { return Colour(light ? pale : dark); };
    surface = pair(0xff192530, 0xfff8eedc);
    canvasBackground = pair(0xff101923, 0xffded2bf);
    insetBackground = pair(0xff101923, 0xffdbccb3);
    rulerSurface = pair(0xff223340, 0xffe9dbc3);
    raisedSurface = pair(0xff223340, 0xfff4ebda);
    dockSurface = surface;
    restingControlSurface = insetBackground;
    text = pair(0xfff3e9d9, 0xff362922);
    mutedText = pair(0xffa3b2bf, 0xff746453);
    border = pair(0xff455463, 0xffbba98f);
    strongBorder = pair(0xff8295a4, 0xff958269);
    selectionOutline = pair(0xffc6d6df, 0xff634632);
    navigationAccent = pair(0xffc4d0d8, 0xff68533f);
    grid = text;
    areaSelection = pair(0xff435d70, 0xffdfb394);
    divider = pair(0xff090f15, 0xff907e67);
    dividerGrip = light ? text.withAlpha(.75f) : strongBorder;
    destructive = pair(0xffff7766, 0xffb72a17);
    meterRose = pair(0xffdc8483, 0xffa54844);
    meterPlum = pair(0xff82465e, 0xffd49491);
    master = pair(0xff64dfcc, 0xff00675f);
    periwinkle = pair(0xff96bcd9, 0xff536877);
    focus = periwinkle;
    copper = pair(0xffed895f, 0xffad4327);
    patternAutomation = copper;
    rollKeys = light ? Amaranth::VectorKeyPalette::Ivory : Amaranth::VectorKeyPalette::Silver;
    bendGrip = pair(0xff68cfca, 0xff006d6b);
    tracks = { copper, periwinkle, pair(0xffeac18b, 0xffaa6d1f), pair(0xff80bab4, 0xff855747),
            pair(0xffd59abc, 0xff88506b), pair(0xffc7c9a2, 0xff4a6665) };
    pitches = std::array<Colour, 12> {
        pair(0xffff976e, 0xff9a3920), pair(0xfff59c76, 0xffaa4726), pair(0xffffb685, 0xffae5523),
        pair(0xfff7bf91, 0xffa46221), pair(0xfff6d7a5, 0xff935e1d), pair(0xffacccda, 0xff73503a),
        pair(0xff99bed5, 0xff695344), pair(0xff85b4e1, 0xff375775), pair(0xff87bfc8, 0xff476579),
        pair(0xff95d2bd, 0xff4a6665), pair(0xffb6d9c2, 0xff62534a), pair(0xffe9dfbf, 0xff783e2e)
    };
}

Font InstrumentTheme::boldFont(float height) {
    return Amaranth::headingFont(height);
}

Colour InstrumentTheme::inkOn(Colour fill) const {
    const bool darkInk = fill.getPerceivedBrightness() > 0.53f;
    return darkInk == mesa ? text : surface;
}

}
