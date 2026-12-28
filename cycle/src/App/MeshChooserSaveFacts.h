#pragma once

#include "MeshPresetSaveFile.h"

struct MeshChooserSaveFacts {
    bool valid {};
    MeshPresetSaveFile::Location location;
    bool createsDirectory {};
    bool overwritesFile {};
};
