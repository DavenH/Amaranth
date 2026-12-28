#pragma once

#include "EffectRowItem.h"

namespace CycleQt {

class EqualizerRowItem : public EffectRowItem {
    Q_OBJECT

public:
    explicit EqualizerRowItem(QQuickItem* parent = nullptr);

protected:
    KnobRects layoutKnobs(EffectRowPresentation::KnobLayout layout) const override;
};

}
