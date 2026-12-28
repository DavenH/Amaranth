#include <limits>

#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QtMath>

#include "NativeCaptionPolicy.h"
#include "NativeControlText.h"
#include "TabbedSelectorItem.h"

namespace CycleQt {
namespace {

QPainterPath nativePath(const juce::Path& source) {
    QPainterPath result;
    result.setFillRule(source.isUsingNonZeroWinding() ? Qt::WindingFill : Qt::OddEvenFill);
    juce::Path::Iterator element(source);
    while (element.next()) {
        switch (element.elementType) {
            case juce::Path::Iterator::startNewSubPath:
                result.moveTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::lineTo:
                result.lineTo(element.x1, element.y1);
                break;
            case juce::Path::Iterator::quadraticTo:
                result.quadTo(element.x1, element.y1, element.x2, element.y2);
                break;
            case juce::Path::Iterator::cubicTo:
                result.cubicTo(element.x1, element.y1, element.x2, element.y2, element.x3, element.y3);
                break;
            case juce::Path::Iterator::closePath:
                result.closeSubpath();
                break;
        }
    }
    return result;
}

QTransform nativeTransform(const juce::AffineTransform& transform) {
    return { transform.mat00, transform.mat10, transform.mat01, transform.mat11, transform.mat02, transform.mat12 };
}

void paintLabel(QPainter& painter, const TabbedSelectorPresentation::Frame& frame,
                const TabbedSelectorPresentation::Label& label, NativeControlText::FittedText* fitted) {
    if (label.bounds.isEmpty() || label.text.isEmpty()) {
        return;
    }
    const auto text = QString::fromUtf8(label.text.toRawUTF8());
    if (fitted != nullptr) {
        const auto bounds = label.bounds.reduced(2, 2);
        painter.save();
        painter.setTransform(nativeTransform(TabbedSelectorPresentation::unscaledTextTransform(frame.geometry, label)), true);
        fitted->drawAligned(painter, text,
                QRectF(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight()),
                NativeCaptionPolicy::navigationHeight, NativeCaptionPolicy::ink(), Qt::AlignHCenter,
                NativeControlText::Face::Small, 1);
        painter.restore();
        return;
    }
    const auto measure = NativeControlText::layout(text, TabbedSelectorPresentation::measurementFontHeight,
                                                  NativeControlText::Face::DefaultSansBold);
    const auto glyphs = NativeControlText::layout(text, InsetLabelPresentation::fontHeight,
                                                 NativeControlText::Face::DefaultSansBold);
    const auto baseline = InsetLabelPresentation::centredBaseline(label.bounds, float(glyphs.metrics.advance),
            float(glyphs.metrics.height), float(glyphs.metrics.ascent));
    painter.save();
    painter.setTransform(nativeTransform(TabbedSelectorPresentation::textTransform(
            frame.geometry, label, qRound(measure.metrics.advance))), true);
    painter.setClipRect(QRect(label.bounds.getX(), label.bounds.getY(), label.bounds.getWidth(), label.bounds.getHeight()),
                        Qt::IntersectClip);
    NativeControlText::draw(painter, glyphs, { baseline.x, baseline.y }, QColor::fromRgba(label.style.bright.getARGB()));
    NativeControlText::draw(painter, glyphs, { baseline.x + label.style.offset.x, baseline.y + label.style.offset.y },
                            QColor::fromRgba(label.style.dim.getARGB()));
    painter.restore();
}

}

TabbedSelectorItem::TabbedSelectorItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    setAcceptTouchEvents(false);
    setActiveFocusOnTab(false);
    setClip(true);
    setOpaquePainting(true);
    const auto clearInactiveHover = [this] {
        if (!isVisible() || !isEnabled()) {
            setHoveredTab(-1);
        }
    };
    connect(this, &QQuickItem::visibleChanged, this, clearInactiveHover);
    connect(this, &QQuickItem::enabledChanged, this, clearInactiveHover);
}

void TabbedSelectorItem::setTabs(const QStringList& tabs) {
    if (m_tabs == tabs) {
        return;
    }
    m_tabs = tabs;
    const bool retireHover = m_hoveredTab >= tabCount();
    if (retireHover) {
        m_hoveredTab = -1;
    }
    refreshFrame();
    const QPointer<TabbedSelectorItem> alive(this);
    Q_EMIT tabsChanged();
    if (alive && retireHover) {
        Q_EMIT hoveredTabChanged();
    }
}

void TabbedSelectorItem::setSelectedTab(int tab) {
    if (m_selectedTab == tab) {
        return;
    }
    m_selectedTab = tab;
    refreshFrame();
    Q_EMIT selectedTabChanged();
}

void TabbedSelectorItem::setLegibleText(bool legible) {
    if (m_legibleText == legible) {
        return;
    }
    m_legibleText = legible;
    update();
    Q_EMIT legibleTextChanged();
}

void TabbedSelectorItem::setHoveredTab(int tab) {
    if (m_hoveredTab == tab) {
        return;
    }
    m_hoveredTab = tab;
    refreshFrame();
    Q_EMIT hoveredTabChanged();
}

void TabbedSelectorItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshFrame();
    }
}

void TabbedSelectorItem::refreshFrame() {
    m_frame.reset();
    constexpr int largest = std::numeric_limits<int>::max();
    if (width() > 0 && height() > 0 && width() < largest && height() < largest) {
        juce::StringArray names;
        for (const auto& name : m_tabs) {
            names.add(juce::String::fromUTF8(name.toUtf8().constData()));
        }
        const auto geometry = TabbedSelectorPresentation::geometry(int(width()), int(height()), tabCount());
        m_frame = std::make_shared<const TabbedSelectorPresentation::Frame>(
                TabbedSelectorPresentation::frame(geometry, names, m_selectedTab, m_hoveredTab));
    }
    update();
}

QRectF TabbedSelectorItem::tabBounds(int index) const {
    if (m_frame == nullptr) {
        return {};
    }
    const auto bounds = TabbedSelectorPresentation::tabBounds(m_frame->geometry, index);
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

int TabbedSelectorItem::tabAt(qreal x, qreal y) const {
    if (m_frame == nullptr || !qIsFinite(x) || !qIsFinite(y)) {
        return -1;
    }
    const auto& geometry = m_frame->geometry;
    if (x < -1 || y < -1 || x > geometry.width || y > geometry.height) {
        return -1;
    }
    return TabbedSelectorPresentation::hitTest(geometry, { juce::roundToInt(x), juce::roundToInt(y) });
}

void TabbedSelectorItem::paint(QPainter* painter) {
    const auto frame = m_frame;
    if (frame == nullptr) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);
    painter->fillRect(boundingRect(), QColor::fromRgba(frame->background.getARGB()));
    for (const auto& shape : frame->shapes) {
        painter->fillPath(nativePath(shape.path), QColor::fromRgba(shape.fill.getARGB()));
        if (shape.selected) {
            painter->fillPath(nativePath(shape.outlinePath), QColor::fromRgba(shape.outline.getARGB()));
        }
    }
    if (m_legibleText) {
        m_labelCaches.resize(frame->labels.size());
    }
    std::size_t index = 0;
    for (const auto& label : frame->labels) {
        paintLabel(*painter, *frame, label, m_legibleText ? &m_labelCaches[index] : nullptr);
        ++index;
    }
    painter->restore();
}

void TabbedSelectorItem::hoverEnterEvent(QHoverEvent* event) {
    event->accept();
    setHoveredTab(tabAt(event->position().x(), event->position().y()));
}

void TabbedSelectorItem::hoverMoveEvent(QHoverEvent* event) {
    event->accept();
    setHoveredTab(tabAt(event->position().x(), event->position().y()));
}

void TabbedSelectorItem::hoverLeaveEvent(QHoverEvent* event) {
    event->accept();
    setHoveredTab(-1);
}

void TabbedSelectorItem::mousePressEvent(QMouseEvent* event) {
    event->ignore();
    if (!event->buttons().testFlag(Qt::LeftButton) || !isEnabled() || !isVisible()) {
        return;
    }
    const int tab = tabAt(event->position().x(), event->position().y());
    const QPointer<TabbedSelectorItem> alive(this);
    setHoveredTab(tab);
    if (!alive || tab < 0) {
        return;
    }
    event->accept();
    Q_EMIT tabActivated(tab);
}

}
