#pragma once

#include "MeshChooserModel.h"

namespace CycleQt {

// Guide-specific owner calls; catalog and toolkit transport live in the common facade.
class GuideMeshChooserModel final : public MeshChooserModel {
public:
    GuideMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
};

}
