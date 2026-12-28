#include <tuple>

#include <Algo/Resampling.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/PluginProcessor.h>
#include <Util/Util.h>

#include "CycleQualityOptions.h"
#include "../Audio/SynthAudioSource.h"
#include "../Util/CycleEnums.h"

CycleQualityOptions::CycleQualityOptions(SingletonRepo& repo) :
        repo     (repo)
    ,   settings (repo.get<Settings>("Settings"))
    ,   source   (repo.get<SynthAudioSource>("SynthAudioSource")) {
}

bool CycleQualityOptions::Facts::operator==(const Facts& other) const {
    return std::tie(realtimeFactor, renderFactor, controlOrder, realtimeResampling,
                   renderResampling, smoothing, realtimeSubsample, renderSubsample)
            == std::tie(other.realtimeFactor, other.renderFactor, other.controlOrder, other.realtimeResampling,
                        other.renderResampling, other.smoothing, other.realtimeSubsample, other.renderSubsample);
}

const std::array<CycleQualityOptions::Choice, 4>& CycleQualityOptions::choices(Control control) {
    static constexpr std::array<Choice, 4> realtimeFactor {{
        { OversampRltm1x, 1, "None" }, { OversampRltm2x, 2, "2x" },
        { OversampRltm4x, 4, "4x" }, { OversampRltm16x, 16, "16x" }
    }};
    static constexpr std::array<Choice, 4> renderFactor {{
        { OversampRend1x, 1, "None" }, { OversampRend2x, 2, "2x" },
        { OversampRend4x, 4, "4x" }, { OversampRend16x, 16, "16x" }
    }};
    static constexpr std::array<Choice, 4> controlOrder {{
        { ControlFreq1024, 10, "40Hz" }, { ControlFreq256, 8, "180Hz" },
        { ControlFreq64, 6, "500Hz" }, { ControlFreq16, 4, "3000Hz" }
    }};
    static constexpr std::array<Choice, 4> realtimeResampling {{
        { ResampAlgoRltmLinear, Resampling::Linear, "Linear" },
        { ResampAlgoRltmHermite, Resampling::Hermite, "Hermite" },
        { ResampAlgoRltmBspline, Resampling::BSpline, "BSpline", false },
        { ResampAlgoRltmSinc, Resampling::Sinc, "Sinc" }
    }};
    static constexpr std::array<Choice, 4> renderResampling {{
        { ResampAlgoRendLinear, Resampling::Linear, "Linear" },
        { ResampAlgoRendHermite, Resampling::Hermite, "Hermite" },
        { ResampAlgoRendBspline, Resampling::BSpline, "BSpline", false },
        { ResampAlgoRendSinc, Resampling::Sinc, "Sinc" }
    }};
    switch (control) {
        case Control::RealtimeFactor:     return realtimeFactor;
        case Control::RenderFactor:       return renderFactor;
        case Control::ControlOrder:       return controlOrder;
        case Control::RealtimeResampling: return realtimeResampling;
        case Control::RenderResampling:   return renderResampling;
    }
    jassertfalse;
    return realtimeFactor;
}

CycleQualityOptions::Facts CycleQualityOptions::facts() const {
    return { settings.getDocumentSettingValue(DocSettings::OversampleFactorRltm),
             settings.getDocumentSettingValue(DocSettings::OversampleFactorRend),
             settings.getDocumentSettingValue(DocSettings::ControlFreq),
             settings.getDocumentSettingValue(DocSettings::ResamplingAlgoRltm),
             settings.getDocumentSettingValue(DocSettings::ResamplingAlgoRend),
             settings.getDocumentSettingValue(DocSettings::ParameterSmoothing),
             settings.getDocumentSettingValue(DocSettings::SubsampleRltm),
             settings.getDocumentSettingValue(DocSettings::SubsampleRend) };
}

int CycleQualityOptions::selectedItem(Control control) const {
    const auto current = facts();
    int value {};
    switch (control) {
        case Control::RealtimeFactor:     value = current.realtimeFactor;     break;
        case Control::RenderFactor:       value = current.renderFactor;       break;
        case Control::ControlOrder:       value = current.controlOrder;       break;
        case Control::RealtimeResampling: value = current.realtimeResampling; break;
        case Control::RenderResampling:   value = current.renderResampling;   break;
    }
    for (const auto& choice : choices(control)) {
        if (choice.value == value) {
            return choice.item;
        }
    }
    return control == Control::ControlOrder ? ControlFreq256 : choices(control).front().item;
}

void CycleQualityOptions::updateLatency() {
  #if PLUGIN_MODE
    repo.get<PluginProcessor>("PluginProcessor").updateLatency();
  #endif
}

CycleQualityOptions::Result CycleQualityOptions::choose(int item, const std::function<void()>& publishModified) {
    const auto before = facts();
    for (const auto control : controls) {
        for (const auto& choice : choices(control)) {
            if (choice.item != item) {
                continue;
            }
            bool dirty {};
            switch (control) {
                case Control::RealtimeFactor: {
                    const int oldFactor = before.realtimeFactor;
                    settings.getDocumentSetting(DocSettings::OversampleFactorRltm) = choice.value;
                    settings.getDocumentSetting(DocSettings::SubsampleRltm) = choice.value > 1;
                    int& renderFactor = settings.getDocumentSetting(DocSettings::OversampleFactorRend);
                    if (renderFactor < choice.value) {
                        renderFactor = choice.value;
                        settings.getDocumentSetting(DocSettings::SubsampleRend) = choice.value > 1;
                    }
                    // Preserve C1's left-associative equality expression exactly.
                    if (((oldFactor == 1) != choice.value) == 1) {
                        updateLatency();
                    }
                    updateLatency();
                    break;
                }
                case Control::RenderFactor:
                    dirty = Util::assignAndWereDifferent(
                            settings.getDocumentSetting(DocSettings::OversampleFactorRend), choice.value);
                    if (dirty && publishModified) {
                        publishModified();
                    }
                    settings.getDocumentSetting(DocSettings::SubsampleRend) = choice.value > 1;
                    updateLatency();
                    break;
                case Control::ControlOrder:
                    dirty = Util::assignAndWereDifferent(
                            settings.getDocumentSetting(DocSettings::ControlFreq), choice.value);
                    if (dirty) {
                        source.controlFreqChanged();
                        if (publishModified) {
                            publishModified();
                        }
                    }
                    break;
                case Control::RealtimeResampling:
                    dirty = Util::assignAndWereDifferent(
                            settings.getDocumentSetting(DocSettings::ResamplingAlgoRltm), choice.value);
                    if (dirty && publishModified) {
                        publishModified();
                    }
                    break;
                case Control::RenderResampling:
                    dirty = Util::assignAndWereDifferent(
                            settings.getDocumentSetting(DocSettings::ResamplingAlgoRend), choice.value);
                    if (dirty && publishModified) {
                        publishModified();
                    }
                    break;
            }
            return { true, facts() != before, dirty };
        }
    }
    return {};
}

CycleQualityOptions::Result CycleQualityOptions::toggleSmoothing() {
    settings.getDocumentSetting(DocSettings::ParameterSmoothing) ^= true;
    return { true, true, false };
}
