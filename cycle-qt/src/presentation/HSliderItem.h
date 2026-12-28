#pragma once

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>
#include <QString>

#include "NativeControlText.h"

namespace CycleQt {

// Toolkit paint and event translation; shared presentation/input own original recipes.
class HSliderItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(double maximum READ maximum WRITE setMaximum NOTIFY maximumChanged)
    Q_PROPERTY(Qt::Orientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    Q_PROPERTY(qreal inputInset READ inputInset NOTIFY inputInsetChanged)
    Q_PROPERTY(QString label READ label WRITE setLabel NOTIFY labelChanged)
    Q_PROPERTY(qreal labelFontHeight READ labelFontHeight WRITE setLabelFontHeight NOTIFY labelFontHeightChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(bool feedbackVisible READ feedbackVisible WRITE setFeedbackVisible NOTIFY feedbackVisibleChanged)
    Q_PROPERTY(float feedbackValue READ feedbackValue WRITE setFeedbackValue NOTIFY feedbackValueChanged)

public:
    using LabelMetrics = NativeControlText::Metrics;

    explicit HSliderItem(QQuickItem* parent = nullptr);

    double value() const { return m_value; }
    double maximum() const { return m_maximum; }
    Qt::Orientation orientation() const { return m_orientation; }
    QString label() const { return m_label; }
    qreal labelFontHeight() const;
    QColor color() const { return m_color; }
    bool feedbackVisible() const { return m_feedbackVisible; }
    float feedbackValue() const { return m_feedbackValue; }
    LabelMetrics labelMetrics() const;
    qreal inputInset() const;
    Q_INVOKABLE double wheelValue(double value, double minimum, double maximum, double interval,
                                  double deltaX, double deltaY, bool reversed) const;

    void setValue(double value);
    void setMaximum(double maximum);
    void setOrientation(Qt::Orientation orientation);
    void setLabel(const QString& label);
    void setLabelFontHeight(qreal height);
    void setColor(const QColor& color);
    void setFeedbackVisible(bool visible);
    void setFeedbackValue(float value);

    void paint(QPainter* painter) override;
    // Preserve the MorphSlider insertion point without importing its panel behavior.
    void paintFirst(QPainter* painter);
    void paintSecond(QPainter* painter);

Q_SIGNALS:
    void valueChanged();
    void maximumChanged();
    void orientationChanged();
    void inputInsetChanged();
    void labelChanged();
    void labelFontHeightChanged();
    void colorChanged();
    void feedbackVisibleChanged();
    void feedbackValueChanged();

private:
    bool m_feedbackVisible {};
    float m_feedbackValue {};
    double m_value {};
    double m_maximum { 1.0 };
    // Zero retains original text; explicit heights opt either orientation into fitting.
    qreal m_labelFontHeight {};
    Qt::Orientation m_orientation { Qt::Horizontal };
    QString m_label;
    QColor m_color;

    QImage m_blackground;
    NativeControlText::FittedText m_labelCache;
};

}
