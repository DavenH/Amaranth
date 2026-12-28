#include <QPainter>
#include <QPainterPath>
#include <QThread>

#include "WorkspaceChromeItem.h"

namespace CycleQt {
namespace {

const std::optional<CycleLayout::Rect>& placement(const CycleLayout::Evaluation& layout,
                                                const CycleLayout::Region& region) {
    if (const auto* leaf = std::get_if<CycleLayout::Leaf>(&region)) {
        return layout.leaves[static_cast<std::size_t>(*leaf)];
    }
    return layout.pairs[static_cast<std::size_t>(std::get<CycleLayout::Pair>(region))];
}

void drawStroke(QPainter& painter, const WorkspacePresentation::RectStroke& stroke) {
    const auto& source = stroke.bounds;
    const QRectF bounds(source.getX(), source.getY(), source.getWidth(), source.getHeight());
    if (bounds.isEmpty()) {
        return;
    }

    // JUCE drawRect fills inward; a centered QPainter stroke would enlarge every pass.
    QPainterPath outline;
    outline.setFillRule(Qt::OddEvenFill);
    outline.addRect(bounds);
    const auto inside = bounds.adjusted(stroke.thickness, stroke.thickness, -stroke.thickness, -stroke.thickness);
    if (!inside.isEmpty()) {
        outline.addRect(inside);
    }
    painter.fillPath(outline, QColor::fromRgba(stroke.colour.getARGB()));
}

}

WorkspaceChromeItem::WorkspaceChromeItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(false);
    setAcceptTouchEvents(false);
    setActiveFocusOnTab(false);
    setClip(true);
}

void WorkspaceChromeItem::setModel(CycleLayoutItem* model) {
    if (m_model == model) {
        return;
    }
    Q_ASSERT(model == nullptr || model->thread() == thread());
    if (m_model != nullptr) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = model;
    if (m_model != nullptr) {
        connect(m_model, &CycleLayoutItem::regionsChanged, this, &WorkspaceChromeItem::synchronizeFrame);
        connect(m_model, &QObject::destroyed, this, [this] {
            m_model = nullptr;
            synchronizeFrame();
            Q_EMIT modelChanged();
        });
    }
    synchronizeFrame();
    Q_EMIT modelChanged();
}

void WorkspaceChromeItem::synchronizeFrame() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto* layout = m_model != nullptr ? m_model->evaluation() : nullptr;
    m_frame.reset();
    if (layout != nullptr) {
        std::vector<CycleLayout::Rect> regions;
        regions.reserve(WorkspacePresentation::outlinedRegions().size());
        for (const auto& region : WorkspacePresentation::outlinedRegions()) {
            if (const auto& bounds = placement(*layout, region)) {
                regions.push_back(*bounds);
            }
        }
        m_frame = std::make_shared<const WorkspacePresentation::Frame>(WorkspacePresentation::frame(regions));
    }
    update();
}

void WorkspaceChromeItem::paint(QPainter* painter) {
    // QQuickPaintedItem blocks GUI mutation while consuming this owning publication.
    const auto frame = m_frame;
    if (frame == nullptr) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing);
    for (const auto& stroke : frame->strokes) {
        drawStroke(*painter, stroke);
    }
    painter->restore();
}

}
