#pragma once

#include <QQuickPaintedItem>

namespace CycleQt {

class TextButtonItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY styleChanged)
    Q_PROPERTY(bool focused READ focused WRITE setFocused NOTIFY styleChanged)

public:
    explicit TextButtonItem(QQuickItem* parent = nullptr);
    bool hovered() const { return m_hovered; }
    bool focused() const { return m_focused; }
    void setHovered(bool value);
    void setFocused(bool value);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void styleChanged();

private:
    template<typename T> void assign(T& field, const T& value);

    bool m_hovered {};
    bool m_focused {};
};

}
