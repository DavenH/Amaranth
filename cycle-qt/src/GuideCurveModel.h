#pragma once

#include <memory>
#include <optional>

#include <QPointer>
#include <QVariantList>
#include <QVariantMap>

#include <App/GuideCurveGraphicSource.h>
#include <App/GuideLayerMembership.h>
#include <Audio/GuideCurveLevelState.h>

#include "NumericCurveSource.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;

// Owns the native numeric publication; the repository retains the selected FX
// rasterizer and the original guide-level/table lifecycle.
class GuideCurveModel final :
        public QObject
    ,   private PresetSession::Listener
    ,   private MeshLibrary::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(QVariantList values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QVariantList levels READ levels NOTIFY changed)
    Q_PROPERTY(bool editing READ editing NOTIFY valuesChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY valuesChanged)
    Q_PROPERTY(int status READ status NOTIFY changed)
    Q_PROPERTY(bool canAdd READ canAdd NOTIFY valuesChanged)
    Q_PROPERTY(bool canRemove READ canRemove NOTIFY valuesChanged)

public:
    GuideCurveModel(CycleEngineBootstrap& engine, PresetSession& session,
                    GraphicProductsModel& products, QObject* parent = nullptr);
    ~GuideCurveModel() override;

    NumericCurveSource* source() { return &m_source; }
    QVariantList values() const;
    QVariantList levels() const;
    bool editing() const { return m_edit.has_value(); }
    bool valid() const { return m_state.valid(); }
    int status() const { return static_cast<int>(m_publication.status); }
    Q_INVOKABLE bool beginEdit(int index);
    Q_INVOKABLE bool updateValue(double value);
    Q_INVOKABLE bool commitEdit();
    Q_INVOKABLE bool cancelEdit();
    Q_INVOKABLE bool setValue(int index, double value);
    Q_INVOKABLE bool setDiscreteValue(int index, double value, bool wheel);
    Q_INVOKABLE QString describe(int index, double value) const;
    bool canAdd() const;
    bool canRemove() const;
    Q_INVOKABLE QVariantMap captureTarget() const;
    Q_INVOKABLE bool addLayer(const QVariantMap& target);
    Q_INVOKABLE bool removeLayer(const QVariantMap& target);

    GuideCurveLevelState::Selection selection() const;
    MeshLibrary::LayerTarget selectionTarget(const MeshLibrary::LayerTarget& context, int index) const;
    bool selectLayer(const MeshLibrary::LayerTarget& context, const MeshLibrary::LayerTarget& destination);

Q_SIGNALS:
    void changed();
    void valuesChanged();

private:
    enum class Preparation { None, Current, Selection, Prepared, PreparedBinding };

    struct Edit {
        MeshLibrary::LayerTarget target;
        GuideCurveLevelState::Parameter parameter;
    };

    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) override;
    void guideInputRetiring(const MeshLibrary::LayerTarget& target) override;
    void layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;
    void layerAdded(int group, int index, MeshLibrary::ChangeCause cause) override;
    void layerRemoved(int group, int index, MeshLibrary::ChangeCause cause) override;
    void queueRefresh(Preparation preparation = Preparation::None);
    void refresh(Preparation preparation);
    bool finishEdit();
    void retireStaleEdit();
    void retireEdit();
    void refreshValues();
    bool realtime() const;
    bool changeMembership(const QVariantMap& target, bool adding);

    bool m_refreshQueued {};
    Preparation m_pending { Preparation::None };
    std::optional<Edit> m_edit;
    GuideCurveLevelState::Snapshot m_state;
    MeshLibrary::LayerTarget m_storageTarget;
    GuideCurveGraphicSource::Publication m_publication;
    std::shared_ptr<const WaveformSnapshot> m_waveform;
    qulonglong m_sourceCopies {};
    qulonglong m_copiedValues {};
    qulonglong m_preparationRequests {};
    qulonglong m_preparedReads {};
    NumericCurveSource m_source;
    GuideCurveGraphicSource& m_graphics;
    GuideLayerMembership m_membership;
    GuideCurveLevelState& m_owner;
    MeshLibrary& m_library;
    Settings& m_settings;
    PresetSession& m_session;
    QPointer<GraphicProductsModel> m_products;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> m_meshSubscription;
};

}
