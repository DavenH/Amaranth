#include <utility>

#include <QMetaObject>

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/WaveShaper.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/WaveshaperPresentation.h>
#include <Util/CycleEnums.h>

#include "WaveshaperCurveModel.h"
#include "domain/NumericWaveformSnapshot.h"

namespace CycleQt {
namespace {
    bool sameWaveform(const Rasterization::SnapshotView& a, const Rasterization::SnapshotView& b) {
        return a.waveX().get() == b.waveX().get() && a.waveX().size() == b.waveX().size()
                && a.waveY().get() == b.waveY().get() && a.waveY().size() == b.waveY().size()
                && a.zeroIndex() == b.zeroIndex() && a.oneIndex() == b.oneIndex()
                && a.isSampleable() == b.isSampleable();
    }
}

WaveshaperCurveModel::WaveshaperCurveModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject    (parent)
    ,   m_source   (WaveshaperPresentation::curve(float(engine.repository().get<AppConstants>("AppConstants")
                            .getRealAppConstant(Constants::WaveshaperPadding))), this)
    ,   m_owner    (engine.audioSource().getWaveshaper())
    ,   m_settings (engine.repository().get<Settings>("Settings")) {
    setObjectName(QStringLiteral("waveshaperCurveModel"));
    refreshCurve();
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
}

WaveshaperCurveModel::~WaveshaperCurveModel() = default;

CurveState WaveshaperCurveModel::readState() const {
    return { m_owner.isEnabled(), m_settings.getGlobalSetting(AppSettings::DrawScales) != 0 };
}

void WaveshaperCurveModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        queueRefresh();
    } else if ((changes & PresetSession::WaveshaperChanged) != 0) {
        m_source.publish(m_source.curve(), readState());
    }
}

void WaveshaperCurveModel::vertexDisplayChanged() {
    const bool drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    m_source.publishState({ m_source.state().active, drawScales });
}

void WaveshaperCurveModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == LayerGroups::GroupWaveshaper) {
        queueRefresh();
    }
}

void WaveshaperCurveModel::effectiveMeshChanged(int group, Mesh*) {
    if (group == LayerGroups::GroupWaveshaper) {
        queueRefresh();
    }
}

void WaveshaperCurveModel::queueRefresh() {
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    // Pull after every listener in the current notification round has finished.
    // The QObject context cancels delivery if this projection is retired first.
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        refreshCurve();
    }, Qt::QueuedConnection);
}

void WaveshaperCurveModel::refreshCurve() {
    auto product = m_owner.renderProduct();
    // Retaining the old immutable view prevents storage-address reuse during this comparison.
    const bool changed = !sameWaveform(product, m_renderProduct);
    m_renderProduct = std::move(product);
    const auto state = readState();
    const auto curve = changed ? numericWaveformSnapshot(m_renderProduct, state.active, state.drawScales)
                              : m_source.curve();
    m_source.publish(curve, state);
}

}
