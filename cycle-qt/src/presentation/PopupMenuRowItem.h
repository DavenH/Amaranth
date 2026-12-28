#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QString>

#include "NativeControlText.h"

namespace CycleQt {

// Rows submit the original custom-file or standard menu recipe.
// Menu owns hover, keyboard selection, activation and submenu behavior.
class PopupMenuRowItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY styleChanged)
    Q_PROPERTY(QString shortcutText READ shortcutText WRITE setShortcutText NOTIFY styleChanged)
    Q_PROPERTY(bool fileEntry READ fileEntry WRITE setFileEntry NOTIFY styleChanged)
    Q_PROPERTY(bool elideLabel READ elideLabel WRITE setElideLabel NOTIFY styleChanged)
    Q_PROPERTY(bool separator READ separator WRITE setSeparator NOTIFY styleChanged)
    Q_PROPERTY(bool highlighted READ highlighted WRITE setHighlighted NOTIFY styleChanged)
    Q_PROPERTY(bool hasSubMenu READ hasSubMenu WRITE setHasSubMenu NOTIFY styleChanged)
    Q_PROPERTY(bool ticked READ ticked WRITE setTicked NOTIFY styleChanged)
    Q_PROPERTY(qreal fontHeight READ fontHeight WRITE setFontHeight NOTIFY styleChanged)
    Q_PROPERTY(QColor textColour READ textColour WRITE setTextColour NOTIFY styleChanged)
    Q_PROPERTY(QColor highlightColour READ highlightColour WRITE setHighlightColour NOTIFY styleChanged)
    Q_PROPERTY(QColor highlightedTextColour READ highlightedTextColour WRITE setHighlightedTextColour NOTIFY styleChanged)

public:
    explicit PopupMenuRowItem(QQuickItem* parent = nullptr);

    QString text() const { return m_text; }
    QString shortcutText() const { return m_shortcutText; }
    bool fileEntry() const { return m_fileEntry; }
    bool elideLabel() const { return m_elideLabel; }
    bool separator() const { return m_separator; }
    bool highlighted() const { return m_highlighted; }
    bool hasSubMenu() const { return m_hasSubMenu; }
    bool ticked() const { return m_ticked; }
    qreal fontHeight() const { return m_fontHeight; }
    QColor textColour() const { return m_textColour; }
    QColor highlightColour() const { return m_highlightColour; }
    QColor highlightedTextColour() const { return m_highlightedTextColour; }
    void setText(const QString& text);
    void setShortcutText(const QString& text);
    void setFileEntry(bool value);
    void setElideLabel(bool value);
    void setSeparator(bool value);
    void setHighlighted(bool value);
    void setHasSubMenu(bool value);
    void setTicked(bool value);
    void setFontHeight(qreal height);
    void setTextColour(const QColor& colour);
    void setHighlightColour(const QColor& colour);
    void setHighlightedTextColour(const QColor& colour);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void styleChanged();

private:
    template<typename T>
    void assign(T& field, const T& value, bool measure = false);
    void refreshImplicitSize();

    bool m_fileEntry {};
    bool m_elideLabel {};
    bool m_separator {};
    bool m_highlighted {};
    bool m_hasSubMenu {};
    bool m_ticked {};
    qreal m_fontHeight { 17 };
    QString m_text;
    QString m_shortcutText;
    QColor m_textColour { 179, 179, 179 };
    QColor m_highlightColour { 0, 0, 0, 179 };
    QColor m_highlightedTextColour { Qt::white };
    NativeControlText::FittedText m_fittedText;
};

}
