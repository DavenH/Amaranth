#pragma once

#include <array>

#include "IconButtonItem.h"

namespace CycleQt {

// The original mesh selector adds its raw oriented pullout above IconButton.
class MeshSelectorItem : public IconButtonItem {
    Q_OBJECT
    Q_PROPERTY(bool horizontal READ horizontal WRITE setHorizontal NOTIFY horizontalChanged)

public:
    explicit MeshSelectorItem(QQuickItem* parent = nullptr);
    bool horizontal() const { return m_horizontal; }
    void setHorizontal(bool horizontal);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void horizontalChanged();

private:
    bool m_horizontal { true };
    std::array<QImage, 2> m_pullouts;
};

}
