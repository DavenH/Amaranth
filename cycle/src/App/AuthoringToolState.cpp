#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Util/CommonEnums.h>

#include "AuthoringToolState.h"
#include "../Util/CycleEnums.h"

AuthoringToolState::AuthoringToolState(SingletonRepo& repo) : settings(repo.get<Settings>("Settings")) {
}

int AuthoringToolState::selected() const {
    return settings.getGlobalSettingValue(AppSettings::Tool);
}

bool AuthoringToolState::select(int tool) {
    auto& current = settings.getGlobalSetting(AppSettings::Tool);
    if (!selectable(tool) || current == tool) {
        return false;
    }
    current = tool;
    return true;
}

bool AuthoringToolState::cycle() {
    return select(nextTool(selected()));
}

bool AuthoringToolState::selectable(int tool) {
    return tool >= Tools::Selector && tool <= Tools::Axe;
}

int AuthoringToolState::nextTool(int current) {
    const int next = current + 1;
    return next > Tools::Axe ? Tools::Selector : next;
}
