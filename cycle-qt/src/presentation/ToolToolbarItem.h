#pragma once

#include "CalloutToolbarItem.h"

namespace CycleQt {

class ToolToolbarItem : public CalloutToolbarItem {
    Q_OBJECT

public:
    explicit ToolToolbarItem(QQuickItem* parent = nullptr);
    Q_INVOKABLE int toolForButton(int index) const;
};

}
