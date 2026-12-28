#pragma once

#include <QColor>
#include <QQuickPaintedItem>

#include <UI/Presentation/TextEditorPresentation.h>

namespace CycleQt {

class TextEditorFrameItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(bool focused READ focused WRITE setFocused NOTIFY styleChanged)
    Q_PROPERTY(bool readOnly READ readOnly WRITE setReadOnly NOTIFY styleChanged)
    Q_PROPERTY(QColor backgroundColour READ backgroundColour WRITE setBackgroundColour NOTIFY styleChanged)
    Q_PROPERTY(QColor textColour READ textColour WRITE setTextColour NOTIFY styleChanged)
    Q_PROPERTY(QColor outlineColour READ outlineColour WRITE setOutlineColour NOTIFY styleChanged)
    Q_PROPERTY(QColor focusedOutlineColour READ focusedOutlineColour WRITE setFocusedOutlineColour NOTIFY styleChanged)
    Q_PROPERTY(QColor selectionColour READ selectionColour CONSTANT)
    Q_PROPERTY(QColor selectedTextColour READ selectedTextColour CONSTANT)
    Q_PROPERTY(QColor caretColour READ caretColour CONSTANT)

public:
    explicit TextEditorFrameItem(QQuickItem* parent = nullptr);
    bool focused() const { return m_focused; }
    bool readOnly() const { return m_readOnly; }
    QColor backgroundColour() const;
    QColor textColour() const;
    QColor outlineColour() const;
    QColor focusedOutlineColour() const;
    QColor selectionColour() const;
    QColor selectedTextColour() const;
    QColor caretColour() const;
    void setFocused(bool focused);
    void setReadOnly(bool readOnly);
    void setBackgroundColour(const QColor& colour);
    void setTextColour(const QColor& colour);
    void setOutlineColour(const QColor& colour);
    void setFocusedOutlineColour(const QColor& colour);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void styleChanged();

private:
    void assignColour(juce::Colour& field, const QColor& value);

    bool m_focused {};
    bool m_readOnly {};
    TextEditorPresentation::Colours m_colours;
};

}
