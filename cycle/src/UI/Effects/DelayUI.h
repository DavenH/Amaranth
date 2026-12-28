#pragma once

#include "GuilessEffect.h"

class CycDelay;

class DelayUI : public DirectEffectUI {
public:
    DelayUI(SingletonRepo* repo, CycDelay* effect);
    String getKnobName(int index) const override;
};
