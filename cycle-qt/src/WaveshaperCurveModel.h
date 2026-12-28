#pragma once

#include <memory>

#include <QObject>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

#include "NumericCurveSource.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;
class Waveshaper;

namespace CycleQt {

class WaveshaperCurveModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)

public:
    // The engine/session outlive this serialized GUI/control-thread projection.
    WaveshaperCurveModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~WaveshaperCurveModel() override;

    NumericCurveSource* source() { return &m_source; }

private:
    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void effectiveMeshChanged(int group, Mesh* mesh) override;
    void queueRefresh();
    void refreshCurve();
    CurveState readState() const;

    bool m_refreshQueued {};
    NumericCurveSource m_source;
    Rasterization::SnapshotView m_renderProduct;
    Waveshaper& m_owner;
    Settings& m_settings;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
