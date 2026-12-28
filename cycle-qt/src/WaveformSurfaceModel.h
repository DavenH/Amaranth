#pragma once

#include <memory>
#include <optional>

#include <QPointer>
#include <QString>

#include <App/GraphicProductsSource.h>

#include "ColumnSurfaceSource.h"
#include "GraphicCompletion.h"
#include "NumericCurveSource.h"
#include "ScalarSurfaceSource.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

class GraphicProductsModel;

// View projection of the one canonical Time publication, never another DSP owner.
class WaveformSurfaceModel final :
        public ScalarSurfaceSource
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(bool scalarSurface READ scalarSurface NOTIFY changed)
    Q_PROPERTY(bool ragged READ ragged NOTIFY changed)
    Q_PROPERTY(CycleQt::ColumnSurfaceSource* fallbackSource READ fallbackSource CONSTANT)

public:
    WaveformSurfaceModel(CycleEngineBootstrap& engine, PresetSession& session,
                         GraphicProductsModel& products, QObject* parent = nullptr);
    ~WaveformSurfaceModel() override;

    NumericCurveSource* source() { return &m_metadata; }
    QString title() const;
    bool scalarSurface() const { return m_recipe != nullptr; }
    bool ragged() const { return m_ragged; }
    // Ragged navigation runs the original Builder, including counted SIMD scratch
    // work, without copying the canonical DTO or rebuilding scalar heights.
    ColumnSurfaceSource* fallbackSource() const;
    void setPreparationObservation(const GraphicPreparationObservation::Handle& observation) { m_observation = observation; }
    std::shared_ptr<const ScalarSurfacePresentation::Recipe> surfaceRecipe() const override { return m_recipe; }

Q_SIGNALS:
    void changed();

private:
    class FallbackSource;
    using Round = GraphicCompletion::Round;
    enum class Layout { Empty, Invalid, Rectangular, Ragged };

    struct Receipt {
        Round round;
        NumericCurveSource::Changes metadata;
    };

    static Layout layout(const GraphicProductsSource::TimeColumns& columns);
    void sessionChanged(unsigned) override {}
    void vertexDisplayChanged() override;
    void queueRefresh();
    void refresh();
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    void install(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns,
                 int style, int activeLayers, bool drawScales, const Round& round);
    bool prepareSurface(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns, int style, bool visible,
                        const Round& round);
    void retainScalarRecipe(const Round& round);
    void publish(const Receipt& receipt);

    bool m_refreshQueued {};
    bool m_surfacePending {};
    bool m_fallbackPending {};
    bool m_changedPending {};
    bool m_visible {};
    bool m_ragged {};
    int m_savedStyle {};
    Layout m_layout { Layout::Empty };
    qulonglong m_publicationPulls {};
    qulonglong m_scalarRecipes {};
    qulonglong m_scalarRecipeValues {};
    GraphicPreparationObservation::Handle m_observation;
    NumericCurveSource m_metadata;
    std::unique_ptr<FallbackSource> m_fallback;
    std::shared_ptr<const GraphicProductsSource::TimeColumns> m_columns;
    std::shared_ptr<const ScalarSurfacePresentation::Recipe> m_recipe;
    std::optional<Receipt> m_receipt;
    QPointer<GraphicProductsModel> m_products;
    Settings& m_settings;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
