#include "UI/WaveformColourStyles.h"

#include <atomic>

namespace CycleV2::WaveformColourStyles {

namespace {
std::atomic<Style> selected { defaultStyle };
}

Style current() { return selected.load(); }
void setCurrent(Style style) { selected.store(style); }

}
