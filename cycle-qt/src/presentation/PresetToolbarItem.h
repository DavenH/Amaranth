#pragma once

#include "CalloutToolbarItem.h"

namespace CycleQt {

class PresetToolbarItem : public CalloutToolbarItem {
    Q_OBJECT

public:
    explicit PresetToolbarItem(QQuickItem* parent = nullptr);
};

}
