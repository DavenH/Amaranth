#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/PointOverlayPresentation.h>

#include "VertexDisplayOptions.h"

VertexDisplayOptions::VertexDisplayOptions(SingletonRepo& repo) :
        settings (repo.get<Settings>("Settings")) {
}

int VertexDisplayOptions::rawHoverOnly() const {
    return settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover);
}

bool VertexDisplayOptions::checked() const {
    return rawHoverOnly() == 1;
}

bool VertexDisplayOptions::toggleHoverOnly() {
    settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) ^= true;
    return true;
}

int VertexDisplayOptions::rawScales() const {
    return settings.getGlobalSettingValue(AppSettings::DrawScales);
}

bool VertexDisplayOptions::scalesChecked() const {
    return rawScales() == 1;
}

bool VertexDisplayOptions::toggleScales() {
    settings.getGlobalSetting(AppSettings::DrawScales) ^= true;
    return true;
}

int VertexDisplayOptions::rawPointSize() const {
    return settings.getGlobalSettingValue(AppSettings::PointSizeScale);
}

VertexDisplayOptions::PointSizeSelection VertexDisplayOptions::selectPointSize(int scale) {
    if (!PointOverlayPresentation::fontStyle(scale).standardSize) {
        return {};
    }
    int& current = settings.getGlobalSetting(AppSettings::PointSizeScale);
    if (current == scale) {
        return { true, false };
    }
    current = scale;
    return { true, true };
}
