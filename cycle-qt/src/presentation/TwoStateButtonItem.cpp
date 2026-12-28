#include <cmath>
#include <limits>

#include <QPainter>
#include <QPainterPath>

#include <UI/Presentation/TwoStateButtonPresentation.h>

#include "TwoStateButtonItem.h"

namespace CycleQt {
namespace {

const QImage& originalAtlas() {
    static const QImage atlas(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"));
    return atlas;
}

QRect nativeRect(const juce::Rectangle<int>& rect) {
    return { rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight() };
}

QImage atlasImage(const QImage& atlas, const QPoint& cell) {
    return atlas.copy(nativeRect(IconButtonPresentation::atlasCell(cell.x(), cell.y())));
}

QPainterPath nativePath(const juce::Path& source) {
    QPainterPath path;
    path.setFillRule(source.isUsingNonZeroWinding() ? Qt::WindingFill : Qt::OddEvenFill);
    juce::Path::Iterator element(source);
    while (element.next()) {
        switch (element.elementType) {
            case juce::Path::Iterator::startNewSubPath:
                path.moveTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::lineTo:
                path.lineTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::quadraticTo:
                path.quadTo(element.x1, element.y1, element.x2, element.y2);
                break;
            case juce::Path::Iterator::cubicTo:
                path.cubicTo(element.x1, element.y1, element.x2, element.y2, element.x3, element.y3);
                break;
            case juce::Path::Iterator::closePath:
                path.closeSubpath();
                break;
        }
    }
    return path;
}

bool hasPaintableBounds(const TwoStateButtonItem& item) {
    constexpr int largest = std::numeric_limits<int>::max();
    return std::isfinite(item.width()) && std::isfinite(item.height())
            && item.width() >= 1 && item.height() >= 1 && item.width() < largest && item.height() < largest;
}

}

TwoStateButtonItem::TwoStateButtonItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_atlas           (originalAtlas()) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    Q_ASSERT_X(!m_atlas.isNull(), "TwoStateButtonItem", "Original Cycle icon atlas is not registered");
    m_images[0] = atlasImage(m_atlas, m_cells[0]);
    m_images[1] = atlasImage(m_atlas, m_cells[1]);
}

bool TwoStateButtonItem::setIconCell(int index, const QPoint& cell) {
    constexpr int size = IconButtonPresentation::cellSize;
    if (cell == m_cells[index] || cell.x() < 0 || cell.y() < 0 || cell.x() >= m_atlas.width() / size || cell.y() >= m_atlas.height() / size) {
        return false;
    }
    m_cells[index] = cell;
    if (m_sources[index].isEmpty()) {
        m_images[index] = atlasImage(m_atlas, cell);
        update();
    }
    return true;
}

bool TwoStateButtonItem::setSource(int index, const QUrl& source) {
    if (m_sources[index] == source) {
        return false;
    }
    QImage image;
    if (source.isEmpty()) {
        image = atlasImage(m_atlas, m_cells[index]);
    } else {
        if (source.scheme() != QStringLiteral("qrc") && !source.isLocalFile()) {
            return false;
        }
        image.load(source.isLocalFile() ? source.toLocalFile() : QStringLiteral(":") + source.path());
        if (image.isNull()) {
            return false;
        }
    }
    m_sources[index] = source;
    m_images[index] = image;
    update();
    return true;
}

void TwoStateButtonItem::setFirstIconCell(const QPoint& cell) {
    if (setIconCell(0, cell)) {
        Q_EMIT firstIconCellChanged();
    }
}

void TwoStateButtonItem::setSecondIconCell(const QPoint& cell) {
    if (setIconCell(1, cell)) {
        Q_EMIT secondIconCellChanged();
    }
}

void TwoStateButtonItem::setFirstSource(const QUrl& source) {
    if (setSource(0, source)) {
        Q_EMIT firstSourceChanged();
    }
}

void TwoStateButtonItem::setSecondSource(const QUrl& source) {
    if (setSource(1, source)) {
        Q_EMIT secondSourceChanged();
    }
}

void TwoStateButtonItem::setButtonState(int state) {
    if (m_buttonState == state) {
        return;
    }
    m_buttonState = state;
    update();
    Q_EMIT buttonStateChanged();
}

void TwoStateButtonItem::paint(QPainter* painter) {
    if (!hasPaintableBounds(*this)) {
        return;
    }
    const auto spec = TwoStateButtonPresentation::calculate({ int(width()), int(height()),
            { m_images[0].width(), m_images[0].height() }, { m_images[1].width(), m_images[1].height() }, m_buttonState });
    const auto& image = m_images[spec.image == TwoStateButtonPresentation::ImageRole::First ? 0 : 1];
    painter->save();
    painter->setClipRect(QRectF(0, 0, int(width()), int(height())), Qt::IntersectClip);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(QRectF(nativeRect(spec.destination)), image, QRectF(nativeRect(spec.source)));
    painter->restore();
}

void TwoStateButtonItem::paintOutline(QPainter* painter) {
    if (!hasPaintableBounds(*this)) {
        return;
    }
    const auto spec = IconButtonPresentation::outline(int(width()), int(height()));
    const auto colour = spec.ink;
    painter->save();
    painter->setClipRect(QRectF(0, 0, int(width()), int(height())), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setOpacity(1);
    painter->fillPath(nativePath(IconButtonPresentation::outlineFill(spec)),
                     QColor(colour.getRed(), colour.getGreen(), colour.getBlue(), colour.getAlpha()));
    painter->restore();
}

}
