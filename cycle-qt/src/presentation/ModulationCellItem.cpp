#include <cmath>
#include <limits>

#include <QLineF>
#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>

#include <UI/Presentation/IconButtonPresentation.h>
#include <UI/Presentation/ModMatrixPresentation.h>

#include "ModulationCellItem.h"

namespace CycleQt {
namespace {

QRectF nativeRect(juce::Rectangle<int> bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

const QImage& originalLock() {
    static const QImage lock = [] {
        const QImage atlas(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"));
        const auto bounds = IconButtonPresentation::atlasCell(8, 8);
        return atlas.copy(QRect(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight()));
    }();
    return lock;
}

QBrush nativeGradient(const ModMatrixPresentation::Cell& cell) {
    const QPointF centre(cell.gradientCentre.x, cell.gradientCentre.y);
    const QPointF edge(cell.gradientEdge.x, cell.gradientEdge.y);
    if (cell.radial) {
        QRadialGradient gradient(centre, QLineF(centre, edge).length());
        gradient.setColorAt(0, nativeColour(cell.gradientStart));
        gradient.setColorAt(1, nativeColour(cell.gradientEnd));
        return { gradient };
    }
    QLinearGradient gradient(centre, edge);
    gradient.setColorAt(0, nativeColour(cell.gradientStart));
    gradient.setColorAt(1, nativeColour(cell.gradientEnd));
    return { gradient };
}

}

ModulationCellItem::ModulationCellItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_lock            (originalLock()) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    Q_ASSERT_X(!m_lock.isNull(), "ModulationCellItem", "Original Cycle icon atlas is not registered");
}

void ModulationCellItem::setDimension(int dimension) {
    if (m_dimension == dimension) {
        return;
    }
    m_dimension = dimension;
    update();
    Q_EMIT dimensionChanged();
}

void ModulationCellItem::setRow(int row) {
    if (m_row == row) {
        return;
    }
    m_row = row;
    update();
    Q_EMIT rowChanged();
}

void ModulationCellItem::setColumn(int column) {
    if (m_column == column) {
        return;
    }
    m_column = column;
    update();
    Q_EMIT columnChanged();
}

void ModulationCellItem::setRowCount(int count) {
    if (m_rowCount == count) {
        return;
    }
    m_rowCount = count;
    update();
    Q_EMIT rowCountChanged();
}

void ModulationCellItem::setColumnCount(int count) {
    if (m_columnCount == count) {
        return;
    }
    m_columnCount = count;
    update();
    Q_EMIT columnCountChanged();
}

void ModulationCellItem::setPressed(bool pressed) {
    if (m_pressed == pressed) {
        return;
    }
    m_pressed = pressed;
    update();
    Q_EMIT pressedChanged();
}

void ModulationCellItem::setEditable(bool editable) {
    if (m_editable == editable) {
        return;
    }
    m_editable = editable;
    update();
    Q_EMIT editableChanged();
}

void ModulationCellItem::paint(QPainter* painter) {
    constexpr int largest = std::numeric_limits<int>::max();
    if (!std::isfinite(width()) || !std::isfinite(height())
            || width() < 1 || height() < 1 || width() >= largest || height() >= largest) {
        return;
    }
    const auto cell = ModMatrixPresentation::cellStyle(int(width()), int(height()),
            m_row, m_column, m_rowCount, m_columnCount, m_dimension, m_pressed, m_editable);
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    painter->fillRect(boundingRect(), nativeColour(cell.background));
    for (const auto& border : cell.borders) {
        painter->fillRect(nativeRect(border), nativeColour(cell.border));
    }
    if (cell.active) {
        painter->fillRect(nativeRect(cell.tile), nativeGradient(cell));
        if (cell.locked) {
            painter->drawImage(QPoint(cell.lockPosition.x, cell.lockPosition.y), m_lock);
        }
    }
    painter->restore();
}

}
