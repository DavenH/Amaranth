#include <cmath>
#include <limits>

#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <UI/Presentation/CubeDisplayPresentation.h>

#include "CubeDisplayItem.h"

namespace CycleQt {
namespace {

QColor nativeColour(juce::Colour colour) {
    return { colour.getRed(), colour.getGreen(), colour.getBlue(), colour.getAlpha() };
}

QPointF nativePoint(juce::Point<float> point) {
    return { point.x, point.y };
}

QRectF nativeRect(juce::Rectangle<float> rect) {
    return { rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight() };
}

void drawFace(QPainter& painter, const CubeDisplayPresentation::Face& face) {
    QPainterPath path;
    path.moveTo(nativePoint(face.points[0]));
    for (int i = 1; i < 4; ++i) {
        path.lineTo(nativePoint(face.points[i]));
    }
    path.closeSubpath();
    const auto centre = nativePoint(face.centre);
    QRadialGradient gradient(centre, QLineF(centre, nativePoint(face.edge)).length());
    gradient.setColorAt(0, nativeColour(face.inner));
    gradient.setColorAt(1, nativeColour(face.outer));
    painter.fillPath(path, gradient);
}

CubeDisplayPresentation::Input presentationInput(const CubeDisplayItem& item) {
    CubeDisplayPresentation::Input input;
    input.width = int(item.width());
    input.height = int(item.height());
    input.time = float(item.time());
    input.red = float(item.red());
    input.blue = float(item.blue());
    input.selectedCorner = item.selectedCorner();
    input.linkTime = item.linkTime();
    input.linkRed = item.linkRed();
    input.linkBlue = item.linkBlue();
    input.envelope = item.envelope();
    const auto corners = item.corners();
    if (!corners.isEmpty()) {
        input.corners.emplace();
        for (int i = 0; i < CubeDisplayPresentation::cornerCount; ++i) {
            const auto& corner = corners[i];
            (*input.corners)[i] = { corner.x(), corner.y(), corner.z() };
        }
    }
    return input;
}

}

CubeDisplayItem::CubeDisplayItem(QQuickItem* parent) :
        QQuickPaintedItem (parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
}

void CubeDisplayItem::setTime(double time) {
    if (!std::isfinite(time) || m_time == time) {
        return;
    }
    m_time = time;
    update();
    Q_EMIT timeChanged();
}

void CubeDisplayItem::setRed(double red) {
    if (!std::isfinite(red) || m_red == red) {
        return;
    }
    m_red = red;
    update();
    Q_EMIT redChanged();
}

void CubeDisplayItem::setBlue(double blue) {
    if (!std::isfinite(blue) || m_blue == blue) {
        return;
    }
    m_blue = blue;
    update();
    Q_EMIT blueChanged();
}

void CubeDisplayItem::setCorners(const QList<QVector3D>& corners) {
    if ((!corners.isEmpty() && corners.size() != CubeDisplayPresentation::cornerCount) || m_corners == corners) {
        return;
    }
    for (const auto& corner : corners) {
        if (!std::isfinite(corner.x()) || !std::isfinite(corner.y()) || !std::isfinite(corner.z())) {
            return;
        }
    }
    m_corners = corners;
    update();
    Q_EMIT cornersChanged();
}

void CubeDisplayItem::setSelectedCorner(int corner) {
    if (corner < -1 || corner >= CubeDisplayPresentation::cornerCount || m_selectedCorner == corner) {
        return;
    }
    m_selectedCorner = corner;
    update();
    Q_EMIT selectedCornerChanged();
}

void CubeDisplayItem::setLinkTime(bool linked) {
    if (m_linkTime == linked) {
        return;
    }
    m_linkTime = linked;
    update();
    Q_EMIT linkTimeChanged();
}

void CubeDisplayItem::setLinkRed(bool linked) {
    if (m_linkRed == linked) {
        return;
    }
    m_linkRed = linked;
    update();
    Q_EMIT linkRedChanged();
}

void CubeDisplayItem::setLinkBlue(bool linked) {
    if (m_linkBlue == linked) {
        return;
    }
    m_linkBlue = linked;
    update();
    Q_EMIT linkBlueChanged();
}

void CubeDisplayItem::setEnvelope(bool envelope) {
    if (m_envelope == envelope) {
        return;
    }
    m_envelope = envelope;
    update();
    Q_EMIT envelopeChanged();
}

void CubeDisplayItem::paint(QPainter* painter) {
    constexpr int largest = std::numeric_limits<int>::max();
    if (!std::isfinite(width()) || !std::isfinite(height()) || width() < 1 || height() < 1
            || width() >= largest || height() >= largest) {
        return;
    }
    const auto input = presentationInput(*this);
    const auto background = CubeDisplayPresentation::background(input.width, input.height);
    const auto foreground = CubeDisplayPresentation::foreground(input);
    painter->save();
    painter->setClipRect(QRect(0, 0, input.width, input.height), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing);
    for (const auto& face : background) {
        drawFace(*painter, face);
    }
    for (const auto& axis : foreground.axes) {
        painter->setPen(QPen(nativeColour(axis.ink), axis.thickness, Qt::SolidLine, Qt::FlatCap));
        painter->drawLine(nativePoint(axis.from), nativePoint(axis.to));
    }
    painter->setPen(Qt::NoPen);
    painter->setBrush(nativeColour(foreground.cursorInk));
    painter->drawEllipse(nativeRect(foreground.cursor));
    if (foreground.hasSelection) {
        for (const auto& face : foreground.faces) {
            drawFace(*painter, face);
        }
        for (int i = 0; i < foreground.markerCount; ++i) {
            const auto& marker = foreground.markers[i];
            painter->setBrush(nativeColour(marker.outerInk));
            painter->drawEllipse(nativeRect(marker.outer));
            painter->setBrush(nativeColour(marker.innerInk));
            painter->drawEllipse(nativeRect(marker.inner));
        }
    }
    painter->restore();
}

}
