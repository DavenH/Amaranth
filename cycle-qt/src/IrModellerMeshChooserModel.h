#pragma once

#include "MeshChooserModel.h"

namespace CycleQt {

// IR owns source completion; the common facade owns Qt menu transport.
class IrModellerMeshChooserModel final : public MeshChooserModel {
public:
    IrModellerMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
};

}
