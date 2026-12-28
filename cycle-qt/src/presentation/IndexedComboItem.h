#pragma once

#include <QColor>
#include <QPainterPath>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QString>

#include <UI/Presentation/ComboBoxPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

// Whole-combo paint product. QML supplies native interaction and leaves its own
// content/indicator empty; this item submits the original body, arrow and label.
class IndexedComboItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(bool pressed READ pressed WRITE setPressed NOTIFY pressedChanged)
    Q_PROPERTY(bool indexed READ indexed WRITE setIndexed NOTIFY indexedChanged)
    Q_PROPERTY(bool compactIndexed READ compactIndexed WRITE setCompactIndexed NOTIFY compactIndexedChanged)
    Q_PROPERTY(QColor backgroundColour READ backgroundColour WRITE setBackgroundColour NOTIFY backgroundColourChanged)
    Q_PROPERTY(QColor outlineColour READ outlineColour WRITE setOutlineColour NOTIFY outlineColourChanged)
    Q_PROPERTY(QColor textColour READ textColour WRITE setTextColour NOTIFY textColourChanged)
    Q_PROPERTY(qreal fontHeight READ fontHeight WRITE setFontHeight NOTIFY fontHeightChanged)
    Q_PROPERTY(QRectF textRect READ textRect NOTIFY layoutChanged)

public:
    explicit IndexedComboItem(QQuickItem* parent = nullptr);

    QString text() const { return m_text; }
    bool pressed() const { return m_pressed; }
    bool indexed() const { return m_indexed; }
    bool compactIndexed() const { return m_compactIndexed; }
    QColor backgroundColour() const { return m_backgroundColour; }
    QColor outlineColour() const { return m_outlineColour; }
    QColor textColour() const { return m_textColour; }
    qreal fontHeight() const;
    QRectF textRect() const;

    void setText(const QString& text);
    void setPressed(bool pressed);
    void setIndexed(bool indexed);
    void setCompactIndexed(bool compact);
    void setBackgroundColour(const QColor& colour);
    void setOutlineColour(const QColor& colour);
    void setTextColour(const QColor& colour);
    void setFontHeight(qreal height);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void textChanged();
    void pressedChanged();
    void indexedChanged();
    void compactIndexedChanged();
    void backgroundColourChanged();
    void outlineColourChanged();
    void textColourChanged();
    void fontHeightChanged();
    void layoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();

    bool m_pressed {};
    bool m_indexed { true };
    bool m_compactIndexed {};
    // Zero follows the original size-dependent font; positive values are explicit overrides.
    qreal m_fontHeight {};
    QString m_text;
    QColor m_backgroundColour { 33, 33, 33 };
    QColor m_outlineColour { Qt::black };
    QColor m_textColour { 179, 179, 179 };
    ComboBoxPresentation::Frame m_frame;
    QPainterPath m_borderOutline;
    NativeControlText::FittedText m_textCache;
};

}
