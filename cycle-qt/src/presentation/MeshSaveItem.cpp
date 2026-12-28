#include <utility>

#include <QPainter>

#include <UI/Presentation/PopupMenuPresentation.h>
#include <UI/Presentation/TextButtonPresentation.h>

#include "MeshSaveItem.h"
#include "NativePath.h"

namespace CycleQt {
namespace {

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

void stroke(QPainter& painter, const juce::Path& path, float thickness,
            const juce::AffineTransform& transform, juce::Colour ink) {
    juce::Path outline;
    juce::PathStrokeType(thickness).createStrokedPath(outline, path, transform);
    painter.fillPath(nativePath(outline), nativeColour(ink));
}

}

MeshSaveItem::MeshSaveItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_style           (MeshSelectorPresentation::saveStyle()) {
    setImplicitWidth(220);
    setImplicitHeight(90);
    setAcceptedMouseButtons(Qt::NoButton);
}

QRectF MeshSaveItem::folderRect() const { return nativeRect(m_frame.folderEditor.translated(m_style.border, m_style.border)); }
QRectF MeshSaveItem::nameRect() const { return nativeRect(m_frame.nameEditor.translated(m_style.border, m_style.border)); }
QRectF MeshSaveItem::saveRect() const { return nativeRect(m_frame.saveButton.translated(m_style.border, m_style.border)); }

QFont MeshSaveItem::editorFont() const {
    return NativeControlText::qmlFont(NativeControlText::layout({}, m_style.editorHeight,
            NativeControlText::Face::DefaultSans).metrics);
}

template<typename T>
void MeshSaveItem::assign(T& field, const T& value) {
    if (field != value) {
        field = value;
        update();
        Q_EMIT styleChanged();
    }
}

void MeshSaveItem::setTargetPoint(const QPointF& point) {
    if (m_targetPoint != point) {
        m_targetPoint = point;
        refreshLayout();
    }
}

void MeshSaveItem::setFolder(const QString& text) { assign(m_folder, text); }
void MeshSaveItem::setName(const QString& text) { assign(m_name, text); }
void MeshSaveItem::setFolderEditing(bool value) { assign(m_folderEditing, value); }
void MeshSaveItem::setNameEditing(bool value) { assign(m_nameEditing, value); }
void MeshSaveItem::setSaveHovered(bool value) { assign(m_saveHovered, value); }
void MeshSaveItem::setSaveFocused(bool value) { assign(m_saveFocused, value); }

void MeshSaveItem::refreshLayout() {
    if (width() <= 2 * m_style.border || height() <= 2 * m_style.border) {
        m_frame = {};
        m_outline.clear();
        update();
        Q_EMIT layoutChanged();
        return;
    }
    m_frame = MeshSelectorPresentation::saveFrame(int(width()) - 2 * m_style.border, int(height()) - 2 * m_style.border);
    m_outline = MeshSelectorPresentation::saveOutline(int(width()), int(height()),
            { float(m_targetPoint.x()), float(m_targetPoint.y()) });
    update();
    Q_EMIT layoutChanged();
}

void MeshSaveItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void MeshSaveItem::paintEditor(QPainter& painter, const QString& text, const juce::Rectangle<int>& bounds,
                               bool editing, NativeControlText::FittedText& fitted) {
    const auto area = nativeRect(bounds);
    const auto ink = editing ? m_style.editingOutline : m_style.editorOutline;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setPen(QPen(nativeColour(ink), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(area.adjusted(0.5, 0.5, -0.5, -0.5));
    painter.restore();
    if (!editing) {
        fitted.draw(painter, text, area.adjusted(5, 1, -5, -1), m_style.editorHeight,
                nativeColour(m_style.editorInk), false, NativeControlText::Face::DefaultSans,
                juce::Font::getDefaultMinimumHorizontalScaleFactor());
    }
}

void MeshSaveItem::paint(QPainter* painter) {
    if (m_outline.isEmpty()) {
        return;
    }
    const auto callout = PopupMenuPresentation::callout(m_outline);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->fillPath(nativePath(callout.outline), nativeColour(callout.fill));
    stroke(*painter, callout.outline, callout.thickness, {}, callout.ink);
    painter->save();
    painter->translate(m_style.border, m_style.border);
    for (const auto& label : { std::pair<const char*, juce::Rectangle<int>> { "folder", m_frame.folderLabel },
                               { "name", m_frame.nameLabel } }) {
        const auto text = NativeControlText::layout(QString::fromLatin1(label.first), m_style.captionHeight);
        const QPointF baseline(label.second.getX(), label.second.getY() + 2);
        NativeControlText::draw(*painter, text, baseline + QPointF(1, 1), nativeColour(m_style.shadowInk));
        NativeControlText::draw(*painter, text, baseline, nativeColour(m_style.captionInk));
    }
    paintEditor(*painter, m_folder, m_frame.folderEditor, m_folderEditing, m_folderText);
    paintEditor(*painter, m_name, m_frame.nameEditor, m_nameEditing, m_nameText);
    painter->translate(m_frame.saveButton.getX(), m_frame.saveButton.getY());
    const auto button = TextButtonPresentation::frame(m_frame.saveButton.getWidth(), m_frame.saveButton.getHeight(),
            m_saveHovered, false, m_saveFocused);
    painter->fillRect(nativeRect(button.fill), nativeColour(button.background));
    stroke(*painter, button.inner, button.thickness, button.strokeTransform, button.innerInk);
    stroke(*painter, button.outer, button.thickness, button.strokeTransform, button.outerInk);
    const auto caption = TextButtonPresentation::text(m_frame.saveButton.getWidth(), m_frame.saveButton.getHeight(), true);
    const auto text = NativeControlText::layout(QStringLiteral("Save"), caption.height, NativeControlText::Face::DefaultSans);
    NativeControlText::draw(*painter, text,
            { (caption.bounds.getWidth() - text.metrics.advance) / 2,
              (caption.bounds.getHeight() - text.metrics.height) / 2 + text.metrics.ascent }, nativeColour(caption.ink));
    painter->restore();
}

}
