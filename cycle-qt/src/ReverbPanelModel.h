#pragma once

#include "EffectPanelModel.h"

class CycleEngineBootstrap;

namespace CycleQt {

class ReverbPanelModel final : public EffectPanelModel {
    Q_OBJECT

public:
    ReverbPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~ReverbPanelModel() override = default;
};

}
