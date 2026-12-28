#include <algorithm>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Util/Util.h>

#include "CycleAudioOptions.h"
#include "../Util/CycleEnums.h"

CycleAudioOptions::CycleAudioOptions(SingletonRepo& repo) :
        settings (repo.get<Settings>("Settings")) {
}

CycleAudioOptions::Facts CycleAudioOptions::facts() const {
    return { settings.getDocumentSettingValue(DocSettings::Declick),
             settings.getDocumentSettingValue(DocSettings::PitchBendRange) };
}

bool CycleAudioOptions::toggleDeclick() {
    settings.getDocumentSetting(DocSettings::Declick) ^= true;
    return true;
}

bool CycleAudioOptions::setPitchBendRange(int range) {
    if (std::find(bendRanges.begin(), bendRanges.end(), range) == bendRanges.end()) {
        return false;
    }
    return Util::assignAndWereDifferent(settings.getDocumentSetting(DocSettings::PitchBendRange), range);
}
