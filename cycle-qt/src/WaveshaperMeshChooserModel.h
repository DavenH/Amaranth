#pragma once

#include "MeshChooserModel.h"

namespace CycleQt {

// The session owns authoring and commands; the common facade owns Qt transport.
class WaveshaperMeshChooserModel final : public MeshChooserModel {
public:
    WaveshaperMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
};

}
