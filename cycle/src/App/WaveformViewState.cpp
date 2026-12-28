#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/DetailReductionPresentation.h>
#include <UI/Presentation/ProcessingStagePresentation.h>
#include <UI/Presentation/TimeSurfaceStylePresentation.h>

#include "WaveformViewState.h"
#include "../Util/CycleEnums.h"

WaveformViewState::WaveformViewState(SingletonRepo& repo) : settings(repo.get<Settings>("Settings")) {
}

bool WaveformViewState::waterfallEnabled() const {
    return settings.getGlobalSettingValue(AppSettings::Waterfall) == 1;
}

bool WaveformViewState::setWaterfall(bool enabled) {
    auto& setting = settings.getGlobalSetting(AppSettings::Waterfall);
    if ((setting == 1) == enabled) {
        return false;
    }
    setting = enabled ? 1 : 0;
    return true;
}

int WaveformViewState::savedTimeSurfaceStyle() const {
    return settings.getDocumentSettingValue(DocSettings::TimeSurfaceStyle);
}

ScalarSurfaceTimeStyle WaveformViewState::timeSurfaceStyle() const {
    return ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(savedTimeSurfaceStyle());
}

bool WaveformViewState::selectTimeSurfaceStyle(int savedIndex) {
    const auto* entry = TimeSurfaceStyles::find(savedIndex);
    if (entry == nullptr) {
        return false;
    }
    settings.getDocumentSetting(DocSettings::TimeSurfaceStyle) = static_cast<int>(entry->style);
    return true;
}

int WaveformViewState::processingStage() const {
    return settings.getGlobalSettingValue(AppSettings::ViewStage);
}

int WaveformViewState::rawDrawWave() const {
    return settings.getGlobalSettingValue(AppSettings::DrawWave);
}

WaveformViewState::Selection WaveformViewState::selectProcessingStage(int stage) {
    if (ProcessingStagePresentation::find(stage) == nullptr) {
        return {};
    }
    auto& current = settings.getGlobalSetting(AppSettings::ViewStage);
    if (current == stage) {
        return { true, false };
    }
    current = stage;
    return { true, true };
}

int WaveformViewState::detailReductionFactor() const {
    return settings.getGlobalSettingValue(AppSettings::ReductionFactor);
}

WaveformViewState::Selection WaveformViewState::selectDetailReduction(int factor) {
    if (DetailReductionPresentation::find(factor) == nullptr) {
        return {};
    }
    auto& current = settings.getGlobalSetting(AppSettings::ReductionFactor);
    if (current == factor) {
        return { true, false };
    }
    current = factor;
    return { true, true };
}
