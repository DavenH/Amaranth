#pragma once

#include <App/CycleQualityOptions.h>
#include <App/SingletonAccessor.h>

#include "JuceHeader.h"

class QualityDialog :
        public Component
    ,   public Button::Listener
    ,   public ComboBox::Listener
    ,   public SingletonAccessor {
public:
    explicit QualityDialog(SingletonRepo* repo);

    void comboBoxChanged(ComboBox* box) override;
    void buttonClicked(Button* button) override;
    void updateSelections();
    void paint(Graphics& g) override;
    void resized() override;
    void triggerOversample(int which);

    // Existing C1 public names retain the shared legacy item values.
    enum {
        OversampRltm1x = CycleQualityOptions::OversampRltm1x,
        OversampRltm2x = CycleQualityOptions::OversampRltm2x,
        OversampRltm4x = CycleQualityOptions::OversampRltm4x,
        OversampRltm16x = CycleQualityOptions::OversampRltm16x,
        OversampRend1x = CycleQualityOptions::OversampRend1x,
        OversampRend2x = CycleQualityOptions::OversampRend2x,
        OversampRend4x = CycleQualityOptions::OversampRend4x,
        OversampRend16x = CycleQualityOptions::OversampRend16x,
        ControlFreq16 = CycleQualityOptions::ControlFreq16,
        ControlFreq64 = CycleQualityOptions::ControlFreq64,
        ControlFreq256 = CycleQualityOptions::ControlFreq256,
        ControlFreq1024 = CycleQualityOptions::ControlFreq1024,
        UseCache = CycleQualityOptions::UseCache,
        ResampAlgoRltmLinear = CycleQualityOptions::ResampAlgoRltmLinear,
        ResampAlgoRltmHermite = CycleQualityOptions::ResampAlgoRltmHermite,
        ResampAlgoRltmBspline = CycleQualityOptions::ResampAlgoRltmBspline,
        ResampAlgoRltmSinc = CycleQualityOptions::ResampAlgoRltmSinc,
        ResampAlgoRendLinear = CycleQualityOptions::ResampAlgoRendLinear,
        ResampAlgoRendHermite = CycleQualityOptions::ResampAlgoRendHermite,
        ResampAlgoRendBspline = CycleQualityOptions::ResampAlgoRendBspline,
        ResampAlgoRendSinc = CycleQualityOptions::ResampAlgoRendSinc,
        HighQualResampling = CycleQualityOptions::HighQualResampling
    };

private:
    CycleQualityOptions options;
    ComboBox rltmOvsp;
    ComboBox rendOvsp;
    ComboBox ctrlFreqCmbo;
    ComboBox rltmAlgoCmbo;
    ComboBox rendAlgoCmbo;
    Label qualityTitle;
    Label modulationTitle;
    Label rltmTitle;
    Label rendTitle;
    Label rltmLabel;
    Label paramSmoothLbl;
    Label rltmHqLabel;
    Label ctrlFreqLbl;
    ToggleButton useSmooth;
};
