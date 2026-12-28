#include <utility>

#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <Audio/Effects/IrModeller.h>
#include <Audio/SynthAudioSource.h>
#include <UI/Presentation/IrModellerPresentation.h>

#include "IrModellerPointEditorModel.h"
#include "GraphicProductsModel.h"
#include "IrModellerCurveModel.h"

namespace CycleQt {

IrModellerPointEditorModel::IrModellerPointEditorModel(CycleEngineBootstrap& engine, PresetSession& session,
        IrModellerCurveModel& curve, QObject* parent) :
        FlatPointEditorModel(session, session.irModellerPoints(), LayerGroups::GroupIrModeller, curve, *curve.source(),
                [padding = session.irModellerPoints().pointerPadding(), &owner = engine.audioSource().getIrModeller()]
                        (const PointPointerFeedback& pointer) {
                    return IrModellerPresentation::pointerCoordinates(pointer.world.x, pointer.world.y, padding,
                                                                      owner.commandedImpulseLength());
                },
                [source = QPointer<IrModellerCurveModel>(&curve), &editor = session.irModellerPoints()] {
                    if (!source || !source->ordinaryPointRefreshAvailable()) {
                        return false;
                    }
                    editor.refresh();
                    return true;
                }, parent)
    ,   m_editor (session.irModellerPoints())
    ,   m_curve  (&curve) {
    setObjectName(QStringLiteral("irModellerPointEditorModel"));
    connect(&curve, &IrModellerCurveModel::authoringChanged, this, &IrModellerPointEditorModel::refresh);
    refresh();
}

IrModellerPointEditorModel::~IrModellerPointEditorModel() {
    m_completionSubscription.reset();
    if (m_products) {
        disconnect(m_products, nullptr, this, nullptr);
    }
}

void IrModellerPointEditorModel::bindProducts(GraphicProductsModel& products) {
    m_completionSubscription.reset();
    m_notice.reset();
    if (m_products) {
        disconnect(m_products, nullptr, this, nullptr);
    }
    m_products = &products;
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); }, GraphicCompletion::Phase::Decoration);
    connect(&products, &GraphicProductsModel::preparationSettled, this, [this] {
        if (curveSource() && m_curve && m_products && !m_curve->admittedRaw(m_products->completedPublication())) {
            refresh();
        }
    });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_notice.reset();
        m_products = nullptr;
    });
    refresh();
}

void IrModellerPointEditorModel::prepareCompleted(const Round& round) {
    const auto raw = curveSource() && m_curve ? m_curve->admittedRaw(round) : std::nullopt;
    if (!raw) {
        return;
    }
    auto installation = m_editor.prepareInstallation(raw->target, raw->raw);
    if (installation) {
        const auto paint = installPaint(installation->product);
        m_notice = Notice { round, std::move(*installation), paint };
    }
}

void IrModellerPointEditorModel::publishCompleted(const Round& round) {
    if (!m_notice || m_notice->round != round || !curveSource() || !m_curve || !m_curve->admittedRaw(round)) {
        return;
    }
    const auto notice = std::exchange(m_notice, std::nullopt);
    const QPointer<IrModellerPointEditorModel> alive(this);
    if (FlatPointEditor::notifyInstallation(notice->installation) && alive && curveSource()
            && m_curve && m_curve->admittedRaw(round)) {
        notifyPaint(notice->paint);
    }
}

}
