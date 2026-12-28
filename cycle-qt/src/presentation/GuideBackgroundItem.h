#pragma once

#include <QPointer>
#include <QQuickPaintedItem>
#include <QVariantList>

#include <UI/Presentation/GuideCurveBackgroundPresentation.h>

#include "../WaveformViewportModel.h"

namespace CycleQt {

// Projects the shared original Guide background into an owning paint recipe.
class GuideBackgroundItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(QVariantList levels READ levels WRITE setLevels NOTIFY levelsChanged)
    Q_PROPERTY(qreal padding READ padding WRITE setPadding NOTIFY paddingChanged)

public:
    explicit GuideBackgroundItem(QQuickItem* parent = nullptr);

    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    void setViewport(WaveformViewportModel* viewport);
    QVariantList levels() const;
    void setLevels(const QVariantList& levels);
    qreal padding() const { return m_view.padding; }
    void setPadding(qreal padding);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void viewportChanged();
    void levelsChanged();
    void paddingChanged();

private:
    void synchronizeBackground();

    GuideCurveBackgroundPresentation::View m_view;
    GuideCurveBackgroundPresentation::Frame m_frame;
    bool m_haveFrame {};
    QPointer<WaveformViewportModel> m_viewport;
};

}
