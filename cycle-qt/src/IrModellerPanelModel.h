#pragma once

#include <QUrl>

#include "EffectPanelModel.h"

class CycleEngineBootstrap;
class IrModeller;
class SingletonRepo;

namespace CycleQt {

class IrModellerPanelModel final : public EffectPanelModel {
    Q_OBJECT
    Q_PROPERTY(bool waveLoaded READ waveLoaded NOTIFY valuesChanged)
    Q_PROPERTY(bool usingWave READ usingWave NOTIFY valuesChanged)
    Q_PROPERTY(QString wavePath READ wavePath NOTIFY valuesChanged)
    Q_PROPERTY(double rawLength READ rawLength NOTIFY valuesChanged)
    Q_PROPERTY(int lengthSamples READ lengthSamples NOTIFY valuesChanged)
    Q_PROPERTY(int waveSampleCount READ waveSampleCount NOTIFY valuesChanged)

public:
    // The engine and session outlive this serialized control-thread projection.
    IrModellerPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~IrModellerPanelModel() override = default;

    bool waveLoaded() const;
    bool usingWave() const;
    QString wavePath() const;
    double rawLength() const;
    int lengthSamples() const;
    int waveSampleCount() const;

    // Resource commands retain the original no-undo policy and refuse active gestures.
    Q_INVOKABLE bool loadWaveFile(const QUrl& file);
    Q_INVOKABLE bool unloadWave();

Q_SIGNALS:
    // Adapter input errors only; decoder failures go to the repository Console.
    void errorOccurred(const QString& message);

private:
    IrModeller& m_owner;
    SingletonRepo& m_repository;
    PresetSession& m_session;
};

}
