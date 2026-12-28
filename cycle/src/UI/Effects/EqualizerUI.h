#pragma once

#include <Design/Updating/Updateable.h>
#include <Obj/Ref.h>

#include "GuilessEffect.h"
#include "../Presentation/EffectKnobPresentation.h"

class Equalizer;

class EqualizerUI :
        public DirectEffectUI
    ,   public Updateable {
public:
    EqualizerUI(SingletonRepo* repo, Equalizer* effect);
    void layoutKnobs(Rectangle<int> rect, Array<int>& knobIdcs, int knobSize, int knobSpacing) override;
    String getKnobName(int index) const override;
    void doLocalUIUpdate() override;
    void performUpdate(UpdateType updateType) override;

private:
    EffectKnobPresentation::Spec knobPresentation(int index) const;

    Ref<Equalizer> equalizer;
};
