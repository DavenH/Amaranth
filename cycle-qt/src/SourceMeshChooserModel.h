#pragma once

#include "MeshChooserModel.h"

namespace CycleQt {

// Source owner wiring; the common facade retains catalog and toolkit lifetime.
class SourceMeshChooserModel final : public MeshChooserModel {
    Q_OBJECT

public:
    enum class Domain { Time, Spectrum };
    Q_ENUM(Domain)

    SourceMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session,
                           Domain domain, QObject* parent = nullptr);
};

}
