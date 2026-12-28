#pragma once

#include "MeshChooserModel.h"

namespace CycleQt {

class EnvelopeMeshChooserModel final : public MeshChooserModel {
    Q_OBJECT

public:
    EnvelopeMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
};

}
