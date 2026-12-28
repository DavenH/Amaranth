#include <utility>

#include <QMetaObject>
#include <QPointer>

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Array/ScopedAlloc.h>
#include <Audio/Effects/IrModeller.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/IrModellerGraphicPresentation.h>
#include <UI/Presentation/IrModellerPresentation.h>

#include "IrModellerCurveModel.h"
#include "GraphicProductsModel.h"
#include "domain/NumericWaveformSnapshot.h"

namespace CycleQt {
namespace {
    bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
        return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
    }

    bool sameWaveform(const Rasterization::SnapshotView& a, const Rasterization::SnapshotView& b) {
        return a.waveX().get() == b.waveX().get() && a.waveX().size() == b.waveX().size()
                && a.waveY().get() == b.waveY().get() && a.waveY().size() == b.waveY().size()
                && a.zeroIndex() == b.zeroIndex() && a.oneIndex() == b.oneIndex()
                && a.isSampleable() == b.isSampleable();
    }

    CurveLayer numericOverlay(const IrModellerWaveProduct& wave) {
        const int size = wave.samples().size();
        ScopedAlloc<float> memory(3 * size);
        BufferXY domain { memory.place(size), memory.place(size) };
        const auto alpha = memory.place(size);
        IrModellerPresentation::prepareSampleOverlay(wave.samples(), domain, alpha);
        auto samples = std::make_shared<WaveformSnapshot>();
        auto fillAlpha = std::make_shared<std::vector<float>>();
        samples->points.reserve(size);
        fillAlpha->reserve(size);
        for (int index = 0; index < size; ++index) {
            samples->points.push_back({ domain.x[index], domain.y[index] });
            fillAlpha->push_back(alpha[index]);
        }
        const auto facts = IrModellerPresentation::style();
        return { std::move(samples), std::move(fillAlpha), CurvePresentation::Section { 0, size },
                 { facts.bipolar, facts.sampleColour, facts.sampleColour, 1.f } };
    }

    juce::String lengthTickText(float worldX, int extent) {
        return IrModellerPresentation::lengthTick(worldX, extent).text;
    }
}

IrModellerCurveModel::IrModellerCurveModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject     (parent)
    ,   m_source    (IrModellerPresentation::curve(), this)
    ,   m_owner     (engine.audioSource().getIrModeller())
    ,   m_library   (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_settings  (engine.repository().get<Settings>("Settings"))
    ,   m_constants (engine.repository().get<AppConstants>("AppConstants")) {
    setObjectName(QStringLiteral("irModellerCurveModel"));
    refreshCurve();
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = engine.repository().get<MeshLibrary>("MeshLibrary").subscribe(*this);
}

IrModellerCurveModel::~IrModellerCurveModel() {
    m_completionSubscription.reset();
    m_sessionSubscription.reset();
    m_meshSubscription.reset();
}

void IrModellerCurveModel::bindProducts(GraphicProductsModel& products) {
    Q_ASSERT(m_products == nullptr);
    if (m_products != nullptr) {
        return;
    }
    m_products = &products;
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_notice.reset();
        m_pendingRaw.reset();
        m_products = nullptr;
    });
}

CurveState IrModellerCurveModel::readState() const {
    return { m_owner.willBeEnabled(), m_settings.getGlobalSetting(AppSettings::DrawScales) != 0 };
}

CurveMetadata IrModellerCurveModel::readMetadata() const {
    const auto text = IrModellerPresentation::lengthAxisStyle(m_settings.getGlobalSetting(AppSettings::PointSizeScale));
    return { NumericAxis { m_owner.commandedImpulseLength(), lengthTickText, std::nullopt,
                          { text.height, text.bottomOffset, text.brightness } } };
}

void IrModellerCurveModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        m_pendingRaw.reset();
        invalidateQueuedRefresh();
    }
    if ((changes & (PresetSession::DocumentChanged | PresetSession::IrModellerChanged)) != 0) {
        queueRefresh();
    }
}

void IrModellerCurveModel::vertexDisplayChanged() {
    const bool drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    m_source.publishLayers(m_source.layers(), { m_source.state().active, drawScales }, readMetadata());
}

void IrModellerCurveModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group != LayerGroups::GroupIrModeller || !m_library.isCurrentLayerTarget(change.target)) {
        return;
    }
    if (change.irDetailReduced && !change.irSourceRequested && !change.bindingPrepared) {
        return;
    }
    if (!change.irSourceRequested && m_pendingRaw && sameTarget(*m_pendingRaw, change.target)
            && currentRawTarget(*m_pendingRaw)) {
        return;
    }
    invalidateQueuedRefresh();
    if (change.irSourceRequested && m_products) {
        m_pendingRaw = change.target;
    } else {
        m_pendingRaw.reset();
        refreshCurve();
    }
}

void IrModellerCurveModel::effectiveMeshChanged(int group, Mesh*, MeshLibrary::ChangeCause cause) {
    if (group != LayerGroups::GroupIrModeller) {
        return;
    }
    if (cause == MeshLibrary::ChangeCause::PreparedContent && m_products) {
        m_pendingRaw = m_library.currentLayerTarget(group);
        invalidateQueuedRefresh();
        return;
    }
    const bool preview = cause == MeshLibrary::ChangeCause::Preview;
    if (preview) {
        m_pendingRaw.reset();
        invalidateQueuedRefresh();
    }
    queueRefresh();
}

void IrModellerCurveModel::invalidateQueuedRefresh() {
    ++m_refreshRevision;
    m_refreshQueued = false;
    m_notice.reset();
}

void IrModellerCurveModel::queueRefresh() {
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    const auto revision = ++m_refreshRevision;
    // Pull after all owner listeners finish; retiring this QObject cancels delivery.
    QMetaObject::invokeMethod(this, [this, revision] {
        if (revision != m_refreshRevision) {
            return;
        }
        m_refreshQueued = false;
        if (m_pendingRaw && currentRawTarget(*m_pendingRaw)) {
            return;
        }
        refreshCurve();
    }, Qt::QueuedConnection);
}

bool IrModellerCurveModel::refreshGraphic() {
    auto product = m_owner.graphicProduct();
    if (product == m_graphicProduct) {
        return false;
    }
    m_preparedGraphic = product != nullptr ? IrModellerGraphicPresentation::prepare(
            product->magnitudes(), product->impulse(), m_constants.getAppConstant(Constants::FreqTensionScale)) : nullptr;
    m_graphicPrepares += product != nullptr ? 1 : 0;
    m_graphicProduct = std::move(product);
    return true;
}

NumericCurveSource::Changes IrModellerCurveModel::installCurve() {
    const auto state = readState();
    auto product = m_owner.renderProduct();
    // Retaining the prior owned view prevents recycled addresses from hiding a replacement.
    const bool authoredChanged = !sameWaveform(product, m_renderProduct);
    m_renderProduct = std::move(product);
    const auto authored = authoredChanged ? numericWaveformSnapshot(m_renderProduct, state.active, state.drawScales)
                                         : m_source.curve();
    m_authoredCopies += authoredChanged && authored != nullptr ? 1 : 0;
    auto wave = m_owner.waveProduct();
    if (wave != m_waveProduct) {
        m_overlay = wave != nullptr ? numericOverlay(*wave) : CurveLayer {};
        m_overlayCopies += wave != nullptr ? 1 : 0;
        m_waveProduct = std::move(wave);
    }
    std::vector<CurveLayer> layers { { authored, nullptr, std::nullopt, m_source.primaryStyle() } };
    if (m_owner.isWavLoaded() && m_overlay.samples != nullptr) {
        layers.push_back(m_overlay);
    }
    m_graphicChangePending |= refreshGraphic();
    return m_source.installLayers(std::move(layers), state, readMetadata());
}

void IrModellerCurveModel::refreshCurve() {
    m_notice.reset();
    const auto changes = installCurve();
    const auto revision = m_refreshRevision;
    const QPointer<IrModellerCurveModel> alive(this);
    m_source.notify(changes);
    if (!alive || revision != m_refreshRevision) {
        return;
    }
    Q_EMIT authoringChanged();
    if (alive && revision == m_refreshRevision && std::exchange(m_graphicChangePending, false)) {
        Q_EMIT graphicChanged();
    }
}

bool IrModellerCurveModel::currentRawTarget(const MeshLibrary::LayerTarget& target) const {
    return target.group == LayerGroups::GroupIrModeller && m_library.isCurrentLayerTarget(target);
}

bool IrModellerCurveModel::currentRawReceipt(const GraphicProductsSource::IrRawReceipt& receipt) const {
    const auto current = m_owner.renderProduct();
    return currentRawTarget(receipt.target) && &receipt.raw.intercepts() == &current.intercepts();
}

bool IrModellerCurveModel::ordinaryPointRefreshAvailable() const {
    return !(m_pendingRaw && currentRawTarget(*m_pendingRaw)) && (!m_products || m_products->isSettled());
}

std::optional<GraphicProductsSource::IrRawReceipt> IrModellerCurveModel::admittedRaw(const Round& round) const {
    if (!m_products || !m_products->isCurrentRound(round) || !round->irRaw
            || !currentRawReceipt(*round->irRaw)
            || &round->irRaw->raw.intercepts() != &m_renderProduct.intercepts()) {
        return std::nullopt;
    }
    return round->irRaw;
}

void IrModellerCurveModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round) || !round->irRaw
            || !currentRawReceipt(*round->irRaw)) {
        return;
    }
    m_pendingRaw.reset();
    invalidateQueuedRefresh();
    m_notice = Notice { round, installCurve() };
}

void IrModellerCurveModel::publishCompleted(const Round& round) {
    if (!m_notice || m_notice->round != round || !m_products || !m_products->isCurrentRound(round)
            || !round->irRaw || !currentRawReceipt(*round->irRaw)) {
        return;
    }
    const auto notice = std::exchange(m_notice, std::nullopt);
    const QPointer<IrModellerCurveModel> alive(this);
    m_source.notify(notice->source);
    if (alive && m_products && m_products->isCurrentRound(round) && currentRawReceipt(*round->irRaw)
            && std::exchange(m_graphicChangePending, false)) {
        Q_EMIT graphicChanged();
    }
}

}
