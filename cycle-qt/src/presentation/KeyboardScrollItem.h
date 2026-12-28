#pragma once

#include <QQuickPaintedItem>

namespace CycleQt {

class KeyboardScrollItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool up READ up WRITE setUp NOTIFY upChanged)
    Q_PROPERTY(bool pressed READ pressed WRITE setPressed NOTIFY pressedChanged)
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY hoveredChanged)

public:
    explicit KeyboardScrollItem(QQuickItem* parent = nullptr);

    bool up() const { return m_up; }
    bool pressed() const { return m_pressed; }
    bool hovered() const { return m_hovered; }
    void setUp(bool up);
    void setPressed(bool pressed);
    void setHovered(bool hovered);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void upChanged();
    void pressedChanged();
    void hoveredChanged();

private:
    bool m_up {};
    bool m_pressed {};
    bool m_hovered {};
};

}
