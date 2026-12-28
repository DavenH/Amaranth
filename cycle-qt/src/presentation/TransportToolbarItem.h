#pragma once

#include <QVariantMap>

#include "CalloutToolbarItem.h"

namespace CycleQt {

class TransportToolbarItem : public CalloutToolbarItem {
    Q_OBJECT
    Q_PROPERTY(QVariantMap pauseButton READ pauseButton CONSTANT)

public:
    explicit TransportToolbarItem(QQuickItem* parent = nullptr);

    QVariantMap pauseButton() const;
};

}
