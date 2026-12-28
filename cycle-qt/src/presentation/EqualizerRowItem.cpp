#include <QQuickItem>

#include <UI/Presentation/EqualizerPresentation.h>

#include "EqualizerRowItem.h"

namespace CycleQt {

EqualizerRowItem::EqualizerRowItem(QQuickItem* parent) :
        EffectRowItem(EqualizerPresentation::minTitleSize, parent) {
}

EqualizerRowItem::KnobRects EqualizerRowItem::layoutKnobs(EffectRowPresentation::KnobLayout layout) const {
    const auto bounds = EqualizerPresentation::knobRects(layout.remaining, int(height()));
    return KnobRects(bounds.begin(), bounds.end());
}

}
