#pragma once

#include "EffectPanelModel.h"

class CycleEngineBootstrap;
class SynthAudioSource;
class Waveshaper;

namespace CycleQt {

class WaveshaperPanelModel final : public EffectPanelModel {
    Q_OBJECT
    Q_PROPERTY(int oversampleFactor READ oversampleFactor NOTIFY valuesChanged)

public:
    // The existing engine and session outlive this control-thread projection.
    WaveshaperPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~WaveshaperPanelModel() override = default;

    int oversampleFactor() const;
    Q_INVOKABLE bool setOversampleFactor(int factor);

private:
    Waveshaper& m_owner;
    SynthAudioSource& m_source;
    PresetSession& m_session;
};

}
