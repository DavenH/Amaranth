#pragma once

#include <QColor>
#include <QQuickPaintedItem>

namespace CycleQt {

// Rotary artwork. The QML control owns input and text.
class KnobItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(int dragSensitivity READ dragSensitivity CONSTANT)

public:
    explicit KnobItem(QQuickItem* parent = nullptr);

    double value() const { return m_value; }
    QColor color() const { return m_color; }
    int dragSensitivity() const;
    Q_INVOKABLE double wheelValue(double value, double deltaX, double deltaY, bool reversed) const;

    void setValue(double value);
    void setColor(const QColor& color);

    void paint(QPainter* painter) override;

Q_SIGNALS:
    void valueChanged();
    void colorChanged();

private:
    double m_value { 0.5 };
    QColor m_color;
};

}
