#include <cmath>
#include <utility>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/GuideCurvePresentation.h>
#include <UI/Presentation/ParameterUpdatePolicy.h>
#include <Util/CycleEnums.h>

#include "GuideCurveModel.h"
#include "GraphicProductsModel.h"
#include "LayerTargetValues.h"
#include "domain/NumericWaveformSnapshot.h"
#include "domain/GuidePointEditor.h"

namespace CycleQt {
namespace {

constexpr int group = LayerGroups::GroupGuideCurve;

bool validParameter(int index) {
    return juce::isPositiveAndBelow(index, 3);
}

double snappedValue(int index, double value) {
    const auto slider = GuideCurvePresentation::sliders()[static_cast<std::size_t>(index)];
    return juce::NormalisableRange<double>(slider.minimum, slider.maximum, slider.interval).snapToLegalValue(value);
}

}

GuideCurveModel::GuideCurveModel(CycleEngineBootstrap& engine, PresetSession& session,
                               GraphicProductsModel& products, QObject* parent) :
        QObject      (parent)
    ,   m_source     (GuideCurvePresentation::viewport(), this)
    ,   m_graphics   (engine.constructGuideGraphicSource())
    ,   m_membership (engine.repository(), m_graphics)
    ,   m_owner      (engine.repository().get<GuideCurveLevelState>("GuideCurveLevelState"))
    ,   m_library    (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_settings   (engine.repository().get<Settings>("Settings"))
    ,   m_session    (session)
    ,   m_products   (&products) {
    setObjectName(QStringLiteral("guideCurveModel"));
    connect(&products, &GraphicProductsModel::changed, this, [this] { queueRefresh(); });
    connect(&products, &GraphicProductsModel::preparationSettled, this, [this] { queueRefresh(); });
    connect(&products, &QObject::destroyed, this, [this] {
        m_products = nullptr;
        queueRefresh();
    });
    m_sessionSubscription = session.subscribe(*this);
    m_meshSubscription = m_library.subscribe(*this);
    queueRefresh(Preparation::Current);
}

GuideCurveModel::~GuideCurveModel() {
    if (m_edit) {
        m_graphics.setParameterDetail(false);
    }
}

QVariantList GuideCurveModel::values() const {
    QVariantList result;
    for (std::size_t index = 0; index < m_state.values.size(); ++index) {
        result.push_back(snappedValue(static_cast<int>(index), m_state.values[index]));
    }
    return result;
}

QVariantList GuideCurveModel::levels() const {
    const auto& levels = m_publication.levels;
    return { levels.noiseLevel, levels.verticalOffsetLevel, levels.phaseOffsetLevel };
}

bool GuideCurveModel::realtime() const {
    return m_settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
}

bool GuideCurveModel::beginEdit(int index) {
    if (m_edit || !validParameter(index)) {
        return false;
    }
    m_state = m_owner.snapshot();
    if (!m_state.valid()) {
        return false;
    }
    m_edit = Edit { m_state.target, static_cast<GuideCurveLevelState::Parameter>(index) };
    if (ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Begin, true, realtime())) {
        m_graphics.setParameterDetail(true);
    }
    Q_EMIT valuesChanged();
    return true;
}

bool GuideCurveModel::updateValue(double value) {
    if (!m_edit) {
        return false;
    }
    const auto edit = *m_edit;
    if (!m_owner.isCurrentTarget(edit.target)) {
        finishEdit();
        return false;
    }
    const bool graphics = ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Live, true, realtime());
    const QPointer<GuideCurveModel> alive(this);
    const bool accepted = m_session.setGuideLevel(edit.target, edit.parameter, value, graphics);
    if (alive) {
        refreshValues();
    }
    return accepted;
}

bool GuideCurveModel::finishEdit() {
    if (!m_edit) {
        return false;
    }
    const auto edit = *m_edit;
    m_edit.reset();
    const bool current = m_owner.isCurrentTarget(edit.target);
    const QPointer<GuideCurveModel> alive(this);
    // The original controls keep accepted values on cancellation. Detail restores
    // even after retirement, while a stale target never requests table work.
    if (!current) {
        m_graphics.setParameterDetail(false);
    }
    const bool accepted = current && m_session.refreshGuideLevels(edit.target, !realtime());
    if (alive) {
        refreshValues();
    }
    return accepted;
}

bool GuideCurveModel::commitEdit() {
    return finishEdit();
}

bool GuideCurveModel::cancelEdit() {
    return finishEdit();
}

bool GuideCurveModel::setValue(int index, double value) {
    return setDiscreteValue(index, value, false);
}

bool GuideCurveModel::setDiscreteValue(int index, double value, bool wheel) {
    if (m_edit || !validParameter(index) || !std::isfinite(value) || value < 0.0 || value > 1.0) {
        return false;
    }
    if (wheel) {
        const QPointer<GuideCurveModel> alive(this);
        if (!beginEdit(index) || !alive) {
            return false;
        }
        const bool updated = updateValue(value);
        if (!alive) {
            return false;
        }
        const bool finished = finishEdit();
        return updated && finished;
    }
    const auto state = m_owner.snapshot();
    if (!state.valid()) {
        return false;
    }
    const QPointer<GuideCurveModel> alive(this);
    const bool graphics = ParameterUpdatePolicy::requestsGraphics(ParameterUpdatePolicy::Phase::Live, true, realtime());
    const bool accepted = m_session.setGuideLevel(state.target, static_cast<GuideCurveLevelState::Parameter>(index), value, graphics);
    if (alive) {
        refreshValues();
    }
    return accepted;
}

QString GuideCurveModel::describe(int index, double value) const {
    if (!validParameter(index)) {
        return {};
    }
    auto slider = GuideCurvePresentation::sliders()[static_cast<std::size_t>(index)];
    return QString::fromStdString((slider.console.toString(value) + " - " + slider.hint).toStdString());
}

QVariantMap GuideCurveModel::captureTarget() const {
    return LayerTargetValues::encode(m_storageTarget);
}

bool GuideCurveModel::canAdd() const {
    return m_membership.canMutate(m_storageTarget);
}

bool GuideCurveModel::canRemove() const {
    return canAdd();
}

bool GuideCurveModel::changeMembership(const QVariantMap& values, bool adding) {
    const auto target = LayerTargetValues::decode(values);
    return target && target->group == group && m_session.changeGuideLayerMembership(*target, adding);
}

bool GuideCurveModel::addLayer(const QVariantMap& target) {
    return changeMembership(target, true);
}

bool GuideCurveModel::removeLayer(const QVariantMap& target) {
    return changeMembership(target, false);
}

GuideCurveLevelState::Selection GuideCurveModel::selection() const {
    return m_owner.selection();
}

MeshLibrary::LayerTarget GuideCurveModel::selectionTarget(const MeshLibrary::LayerTarget& context, int index) const {
    return m_owner.selectionTarget(context, index);
}

bool GuideCurveModel::selectLayer(const MeshLibrary::LayerTarget& context, const MeshLibrary::LayerTarget& destination) {
    if (context.group != group || destination.group != group
            || !m_library.isCurrentLayerTarget(context) || !m_library.isLayerTarget(destination)) {
        return false;
    }
    const QPointer<GuideCurveModel> alive(this);
    auto& points = m_session.guidePoints();
    if (points.editing() && !points.finish()) {
        return false;
    }
    if (!alive) {
        return false;
    }
    return m_owner.selectLayer(context, destination);
}

void GuideCurveModel::retireStaleEdit() {
    if (m_edit && !m_owner.isCurrentTarget(m_edit->target)) {
        retireEdit();
    }
}

void GuideCurveModel::retireEdit() {
    m_edit.reset();
    m_graphics.setParameterDetail(false);
    Q_EMIT valuesChanged();
}

void GuideCurveModel::refreshValues() {
    m_state = m_owner.snapshot();
    m_storageTarget = m_owner.selection().source;
    Q_EMIT valuesChanged();
}

void GuideCurveModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        const QPointer<GuideCurveModel> alive(this);
        retireStaleEdit();
        if (alive) {
            queueRefresh(Preparation::Current);
        }
    } else if ((changes & PresetSession::StateChanged) != 0) {
        queueRefresh();
    }
}

void GuideCurveModel::vertexDisplayChanged() {
    m_publication.drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    m_source.publishState({ m_source.state().active, m_publication.drawScales });
}

void GuideCurveModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == group && m_library.isCurrentLayerTarget(change.target)) {
        queueRefresh(change.bindingPrepared ? Preparation::PreparedBinding
                : change.selectedBindingChanged ? Preparation::Selection : Preparation::Prepared);
    }
}

void GuideCurveModel::guideInputRetiring(const MeshLibrary::LayerTarget& target) {
    if (m_edit && m_edit->target.generation == target.generation && m_edit->target.slot == target.slot
            && m_edit->target.group == target.group && m_edit->target.layer == target.layer) {
        retireEdit();
    }
}

void GuideCurveModel::layerChanged(int layerGroup, int, MeshLibrary::ChangeCause cause, int) {
    if (layerGroup != group) {
        return;
    }
    if (cause == MeshLibrary::ChangeCause::PreparedMembership || cause == MeshLibrary::ChangeCause::PreparedContent) {
        // The Session supplies the target-checked completed binding. A later
        // raw listener can run after a reentrant selection and must not erase it.
        queueRefresh();
        return;
    }
    const QPointer<GuideCurveModel> alive(this);
    retireStaleEdit();
    if (alive) {
        queueRefresh(cause == MeshLibrary::ChangeCause::Selection ? Preparation::Selection : Preparation::Current);
    }
}

void GuideCurveModel::effectiveMeshChanged(int layerGroup, Mesh* mesh, MeshLibrary::ChangeCause cause) {
    if (layerGroup == group && cause != MeshLibrary::ChangeCause::Selection) {
        if (cause == MeshLibrary::ChangeCause::Preview) {
            if (mesh == m_library.getEffectiveMesh(group)) {
                queueRefresh(Preparation::PreparedBinding);
            }
        } else {
            queueRefresh(cause == MeshLibrary::ChangeCause::PreparedMembership || cause == MeshLibrary::ChangeCause::PreparedContent
                    ? Preparation::None : Preparation::Current);
        }
    }
}

void GuideCurveModel::layerAdded(int layerGroup, int, MeshLibrary::ChangeCause cause) {
    layerChanged(layerGroup, -1, cause, -1);
}

void GuideCurveModel::layerRemoved(int layerGroup, int, MeshLibrary::ChangeCause cause) {
    layerChanged(layerGroup, -1, cause, -1);
}

void GuideCurveModel::queueRefresh(Preparation preparation) {
    // A level-table publication cannot retire a pending binding change. A
    // completed membership command also establishes the selected binding.
    if (preparation != Preparation::None && (preparation != Preparation::Prepared
            || m_pending == Preparation::None || m_pending == Preparation::Prepared)) {
        m_pending = preparation;
    }
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        if (m_products != nullptr && !m_products->isSettled()) {
            return;
        }
        refresh(std::exchange(m_pending, Preparation::None));
    }, Qt::QueuedConnection);
}

void GuideCurveModel::refresh(Preparation preparation) {
    bool copied = preparation != Preparation::None;
    if (m_products == nullptr) {
        m_publication = {};
        m_state = {};
        m_storageTarget = {};
        m_waveform.reset();
        copied = true;
    } else {
        if (preparation == Preparation::Prepared || preparation == Preparation::PreparedBinding) {
            m_publication = m_graphics.preparedCurrent();
            ++m_preparedReads;
        } else if (preparation != Preparation::None) {
            m_publication = preparation == Preparation::Selection
                    ? m_graphics.prepareLayerSelection() : m_graphics.prepareCurrent();
            ++m_preparationRequests;
        } else {
            const auto metadata = m_graphics.inspectCurrent();
            m_publication.levels = metadata.levels;
            m_publication.drawScales = metadata.drawScales;
        }
        m_state = m_owner.snapshot();
        m_storageTarget = m_owner.selection().source;
        if (copied) {
            m_waveform = numericWaveformSnapshot(m_publication.snapshot, true, m_publication.drawScales);
            if (m_waveform) {
                ++m_sourceCopies;
                m_copiedValues += m_waveform->points.size();
            }
        }
    }
    const QPointer<GuideCurveModel> alive(this);
    const CurveState state { true, m_publication.drawScales };
    if (copied) {
        m_source.publish(m_waveform, state);
    } else {
        m_source.publishLayers(m_source.layers(), state, m_source.metadata());
    }
    if (alive) {
        Q_EMIT changed();
    }
    if (alive) {
        Q_EMIT valuesChanged();
    }
}

}
