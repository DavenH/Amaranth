#pragma once

#include "TextButtonItem.h"

namespace CycleQt {

class FileBrowserUpItem : public TextButtonItem {
    Q_OBJECT

public:
    explicit FileBrowserUpItem(QQuickItem* parent = nullptr);
    void paint(QPainter* painter) override;
};

}
