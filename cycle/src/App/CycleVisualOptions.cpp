#include <tuple>

#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "CycleVisualOptions.h"
#include "../Util/CycleEnums.h"

CycleVisualOptions::CycleVisualOptions(SingletonRepo& repo) :
        settings (repo.get<Settings>("Settings")) {
}

bool CycleVisualOptions::Facts::operator==(const Facts& other) const {
    return std::tie(snapMode, collisionDetection, updateGfxRealtime, selectWithRight, nativeDialogs)
            == std::tie(other.snapMode, other.collisionDetection, other.updateGfxRealtime,
                        other.selectWithRight, other.nativeDialogs);
}

CycleVisualOptions::Facts CycleVisualOptions::facts() const {
    return { settings.getGlobalSettingValue(AppSettings::SnapMode),
             settings.getGlobalSettingValue(AppSettings::CollisionDetection),
             settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime),
             settings.getGlobalSettingValue(AppSettings::SelectWithRight),
             settings.getGlobalSettingValue(AppSettings::NativeDialogs) };
}

bool CycleVisualOptions::assign(int setting, bool checked) {
    int& value = settings.getGlobalSetting(setting);
    const int next = checked ? 1 : 0;
    const bool changed = value != next;
    value = next;
    return changed;
}

bool CycleVisualOptions::setSnapToGrid(bool checked) {
    return assign(AppSettings::SnapMode, checked);
}

bool CycleVisualOptions::setPreventLineCollisions(bool checked) {
    return assign(AppSettings::CollisionDetection, checked);
}

bool CycleVisualOptions::setUpdateGraphicsDuringDrags(bool checked) {
    return assign(AppSettings::UpdateGfxRealtime, checked);
}

bool CycleVisualOptions::setSelectWithRightClick(bool checked) {
    return assign(AppSettings::SelectWithRight, checked);
}

bool CycleVisualOptions::setNativeFileDialogs(bool checked) {
    return assign(AppSettings::NativeDialogs, checked);
}

bool CycleVisualOptions::useNativeChooser(bool forDirectory) const {
    return settings.getGlobalSettingValue(AppSettings::NativeDialogs) == 1 || forDirectory;
}
