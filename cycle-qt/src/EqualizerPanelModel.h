#pragma once

#include "EffectPanelModel.h"

class CycleEngineBootstrap;

namespace CycleQt {

class EqualizerPanelModel final : public EffectPanelModel {
    Q_OBJECT

public:
    EqualizerPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~EqualizerPanelModel() override = default;
};

}
