#include <cmath>
#include <limits>

#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <UI/Presentation/IconButtonPresentation.h>

#include "IconButtonItem.h"
#include "NativePath.h"

namespace CycleQt {
namespace {

using IconButtonPresentation::EffectKind;

const QImage& originalAtlas() {
    static const QImage atlas(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"));
    return atlas;
}

QColor nativeColour(juce::Colour colour) {
    return { colour.getRed(), colour.getGreen(), colour.getBlue(), colour.getAlpha() };
}

template<typename T>
QRectF nativeRect(const juce::Rectangle<T>& rect) {
    return { qreal(rect.getX()), qreal(rect.getY()), qreal(rect.getWidth()), qreal(rect.getHeight()) };
}

QImage effectImage(const QImage& image, const IconButtonPresentation::Effect& style) {
    // Native smooth resampling supplies a soft alpha footprint, not a copied SDK blur kernel.
    // Only asset changes prepare these images; hover/press/pending updates merely select a pass.
    const QSize reduced(qMax(1, qRound(image.width() / style.radius)), qMax(1, qRound(image.height() / style.radius)));
    const auto soft = image.scaled(reduced, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            .scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QImage tinted(image.size(), QImage::Format_ARGB32_Premultiplied);
    tinted.fill(nativeColour(style.colour));
    QPainter painter(&tinted);
    // Texture masking retains premultiplied RGB on the supported Qt backend's translucent tint path.
    painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    painter.drawImage(QPoint(0, 0), soft);
    painter.end();
    return tinted;
}

bool hasPaintableBounds(const IconButtonItem& item) {
    constexpr int largest = std::numeric_limits<int>::max();
    return std::isfinite(item.width()) && std::isfinite(item.height())
            && item.width() >= 1 && item.height() >= 1 && item.width() < largest && item.height() < largest;
}

void drawHighlight(QPainter& painter, const IconButtonPresentation::Highlight& tint) {
    if (!tint.visible) {
        return;
    }
    QRadialGradient gradient(QPointF(tint.centre.x, tint.centre.y), tint.centre.getDistanceFrom(tint.edge));
    gradient.setColorAt(0, nativeColour(tint.inner));
    gradient.setColorAt(1, nativeColour(tint.outer));
    painter.setOpacity(tint.opacity);
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(nativeRect(tint.bounds), tint.cornerRadius, tint.cornerRadius);
}

void drawSprite(QPainter& painter, const IconButtonPresentation::Result& spec,
                const QImage& image, const QImage& effectImage) {
    if (spec.effect.kind != EffectKind::None) {
        painter.setOpacity(spec.effect.opacity);
        painter.drawImage(QPoint(spec.effect.offset.x, spec.effect.offset.y), effectImage);
        painter.drawImage(QPoint(0, 0), image);
    }
    painter.setOpacity(spec.image.opacity);
    painter.drawImage(nativeRect(spec.image.bounds), image);
}

void drawPower(QPainter& painter, const IconButtonPresentation::Power& power) {
    if (power.visible) {
        painter.setOpacity(1);
        painter.setPen(Qt::NoPen);
        painter.setBrush(nativeColour(power.ink));
        painter.drawEllipse(nativeRect(power.bounds));
    }
}

}

IconButtonItem::IconButtonItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_atlas           (originalAtlas()) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    Q_ASSERT_X(!m_atlas.isNull(), "IconButtonItem", "Original Cycle icon atlas is not registered");
    prepareImage();
}

void IconButtonItem::prepareImage() {
    const auto rect = IconButtonPresentation::atlasCell(m_iconCell.x(), m_iconCell.y());
    auto image = m_source.isEmpty() ? m_atlas.copy(QRect(rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight())) : m_customImage;
    if (!m_sourceRect.isEmpty()) {
        image = image.copy(m_sourceRect.intersected(image.rect()));
    }
    m_image = image;
    m_effectImages.clear();
    m_effectImages.resize(int(EffectKind::Pending) + 1);
    if (!image.isNull()) {
        for (const auto kind : { EffectKind::Shadow, EffectKind::Hover, EffectKind::Pressed, EffectKind::Pending }) {
            m_effectImages[int(kind)] = effectImage(image, IconButtonPresentation::effectStyle(kind));
        }
    }
    update();
}

void IconButtonItem::setIconCell(const QPoint& cell) {
    constexpr int size = IconButtonPresentation::cellSize;
    if (cell == m_iconCell || cell.x() < 0 || cell.y() < 0 || cell.x() >= m_atlas.width() / size || cell.y() >= m_atlas.height() / size) {
        return;
    }
    m_iconCell = cell;
    prepareImage();
    Q_EMIT iconCellChanged();
}

void IconButtonItem::setSource(const QUrl& source) {
    if (m_source == source) {
        return;
    }
    QImage image;
    if (!source.isEmpty()) {
        if (source.scheme() != QStringLiteral("qrc") && !source.isLocalFile()) {
            return;
        }
        image.load(source.isLocalFile() ? source.toLocalFile() : QStringLiteral(":") + source.path());
        if (image.isNull()) {
            return;
        }
    }
    m_source = source;
    m_customImage = image;
    prepareImage();
    Q_EMIT sourceChanged();
}

void IconButtonItem::setSourceRect(const QRect& rect) {
    if (m_sourceRect == rect) {
        return;
    }
    const auto size = m_source.isEmpty() ? QSize(IconButtonPresentation::cellSize, IconButtonPresentation::cellSize) : m_customImage.size();
    if (!rect.isEmpty() && rect.intersected(QRect(QPoint(), size)).isEmpty()) {
        return;
    }
    m_sourceRect = rect;
    prepareImage();
    Q_EMIT sourceRectChanged();
}

void IconButtonItem::setApplicable(bool value) {
    if (m_applicable == value) {
        return;
    }
    m_applicable = value;
    update();
    Q_EMIT applicableChanged();
}

void IconButtonItem::setHighlit(bool value) {
    if (m_highlit == value) {
        return;
    }
    m_highlit = value;
    update();
    Q_EMIT highlitChanged();
}

void IconButtonItem::setPowered(bool value) {
    if (m_powered == value) {
        return;
    }
    m_powered = value;
    update();
    Q_EMIT poweredChanged();
}

void IconButtonItem::setHovered(bool value) {
    if (m_hovered == value) {
        return;
    }
    m_hovered = value;
    update();
    Q_EMIT hoveredChanged();
}

void IconButtonItem::setPressed(bool value) {
    if (m_pressed == value) {
        return;
    }
    m_pressed = value;
    update();
    Q_EMIT pressedChanged();
}

void IconButtonItem::setPendingCount(int count) {
    if (m_pendingCount == count) {
        return;
    }
    m_pendingCount = count;
    update();
    Q_EMIT pendingCountChanged();
}

void IconButtonItem::paint(QPainter* painter) {
    if (!hasPaintableBounds(*this) || m_image.isNull()) {
        return;
    }
    const auto spec = IconButtonPresentation::calculate({ int(width()), int(height()), m_image.width(), m_image.height(),
            m_applicable, m_highlit, m_powered, m_hovered, m_pressed, m_pendingCount });
    painter->save();
    painter->setClipRect(QRectF(0, 0, int(width()), int(height())), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    drawHighlight(*painter, spec.highlight);
    drawSprite(*painter, spec, m_image, m_effectImages[int(spec.effect.kind)]);
    drawPower(*painter, spec.power);
    painter->restore();
}

void IconButtonItem::paintOutline(QPainter* painter) {
    if (!hasPaintableBounds(*this)) {
        return;
    }
    const auto spec = IconButtonPresentation::outline(int(width()), int(height()));
    painter->save();
    painter->setClipRect(QRectF(0, 0, int(width()), int(height())), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setOpacity(1);
    painter->fillPath(nativePath(IconButtonPresentation::outlineFill(spec)), nativeColour(spec.ink));
    painter->restore();
}

}
