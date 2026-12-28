#pragma once

#include <vector>

#include <QFont>
#include <QImage>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <UI/Presentation/EffectRowPresentation.h>

namespace CycleQt {

// Literal native paint/rectangle translation of the shared original effect row.
class EffectRowItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QStringList captions READ captions WRITE setCaptions NOTIFY captionsChanged)
    Q_PROPERTY(QVariantList knobRects READ knobRects NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList captionRects READ captionRects NOTIFY layoutChanged)
    Q_PROPERTY(QRectF titleRect READ titleRect NOTIFY layoutChanged)
    Q_PROPERTY(QFont titleFont READ titleFont CONSTANT)
    Q_PROPERTY(QRectF enableRect READ enableRect NOTIFY layoutChanged)

public:
    explicit EffectRowItem(QQuickItem* parent = nullptr);

    QString title() const { return m_title; }
    QStringList captions() const { return m_captions; }
    QVariantList knobRects() const;
    QVariantList captionRects() const;
    QRectF titleRect() const;
    QFont titleFont() const;
    QRectF enableRect() const;
    void setTitle(const QString& title);
    void setCaptions(const QStringList& captions);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void titleChanged();
    void captionsChanged();
    void layoutChanged();

protected:
    using KnobRects = std::vector<juce::Rectangle<int>>;

    EffectRowItem(int minTitleSize, QQuickItem* parent);
    virtual void layoutExtras(EffectRowPresentation::Frame& frame);
    virtual KnobRects layoutKnobs(EffectRowPresentation::KnobLayout layout) const;
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void refreshLayout();

private:
    const int m_minTitleSize;
    QString m_title;
    QStringList m_captions;
    QImage m_background;
    EffectRowPresentation::Frame m_frame;
    KnobRects m_knobs;
};

}
