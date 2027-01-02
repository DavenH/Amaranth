#include "Nodes/Trimesh/Rendering/OutputScaleControlRenderer.h"

#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Audio/CycleDsp/SpectralLayerCore.h>
#include <UI/HeadingFont.h>
#include <UI/Properties/RotaryDial.h>

namespace CycleV2 {

String OutputScaleControlRenderer::valueText(PortDomain domain, float value) {
    if (domain == PortDomain::TimeSignal) {
        const float db = Decibels::gainToDecibels(CycleDsp::outputGain(value));
        return String(db > 0.05f ? "+" : "") + String(db, 1) + " dB";
    }

    using CycleDsp::SpectralLayerCore;
    const float scale = domain == PortDomain::SpectralPhaseSignal
            ? SpectralLayerCore::phaseOffsetScale(value) : SpectralLayerCore::magnitudeRangeScale(value);
    return String(scale, scale < 1.f ? 3 : 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".")
            + String::charToString(0xd7);
}

void OutputScaleControlRenderer::draw(Graphics& g, Rectangle<float> bounds, PortDomain domain, float value) {
    const bool compact = bounds.getWidth() < 110.f;
    const String name = domain == PortDomain::TimeSignal ? "Gain"
            : domain == PortDomain::SpectralPhaseSignal ? "Width" : "Range";
    const Amaranth::Properties::DialColours colours {
            Colour(0xff495969), Colour(0xffafc9e6), Colour(0xffe2e8ef),
            Colour(0xff141c25), Colour(0xff4a5b6d), Colour(0xffe8f2fc)
    };
    Amaranth::Properties::paintRotaryDial(g, bounds.removeFromLeft(38.f), value, 0.5f, colours, false, 0.8f);
    bounds.removeFromLeft(3.f);
    g.setFont(Amaranth::headingFont(13.f));
    g.setColour(Colour(0xffb1c0d0));
    g.drawText((compact ? "" : "Output ") + name, bounds.removeFromTop(19.f), Justification::bottomLeft);
    g.setColour(Colour(0xffedf2f8));
    g.setFont(Amaranth::headingFont(14.f));
    g.drawText(valueText(domain, value), bounds, Justification::topLeft);
}

}
