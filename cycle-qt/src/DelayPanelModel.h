#pragma once

#include "EffectPanelModel.h"

class CycleEngineBootstrap;

namespace CycleQt {

class DelayPanelModel final : public EffectPanelModel {
    Q_OBJECT

public:
    DelayPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~DelayPanelModel() override = default;
};

}
