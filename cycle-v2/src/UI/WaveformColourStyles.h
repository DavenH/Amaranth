#pragma once

#include <UI/WaveformGradients.h>

namespace CycleV2::WaveformColourStyles {
using Amaranth::WaveformGradients::Style;
using Amaranth::WaveformGradients::Entry;
using Amaranth::WaveformGradients::entries;
using Amaranth::WaveformGradients::defaultStyle;
using Amaranth::WaveformGradients::find;
using Amaranth::WaveformGradients::id;
using Amaranth::WaveformGradients::fromId;
using Amaranth::WaveformGradients::gradient;

// Dark backing preserves the translucent fill brightness while subduing the grid below it.
inline constexpr int fillGridBacking = 2;

Style current();
void setCurrent(Style style);

}
