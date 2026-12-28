#pragma once

#include <QColor>
#include <QFont>
#include <QQuickPaintedItem>

#include <UI/Presentation/FileBrowserPresentation.h>
#include <UI/Presentation/PresetFileChooserPresentation.h>

#include "NativeControlText.h"

namespace CycleQt {

class PresetFileChooserItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QRectF pathRect READ pathRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF upRect READ upRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF listRect READ listRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF filenameRect READ filenameRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF tagsRect READ tagsRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF authorRect READ authorRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF packRect READ packRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF saveRect READ saveRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF cancelRect READ cancelRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF newFolderRect READ newFolderRect NOTIFY layoutChanged)
    Q_PROPERTY(QFont editorFont READ editorFont CONSTANT)
    Q_PROPERTY(QFont pathFont READ pathFont CONSTANT)
    Q_PROPERTY(int scrollbarWidth READ scrollbarWidth CONSTANT)
    Q_PROPERTY(QColor listOutlineColour READ listOutlineColour CONSTANT)
    Q_PROPERTY(QColor windowColour READ windowColour CONSTANT)
    Q_PROPERTY(QColor editorColour READ editorColour CONSTANT)
    Q_PROPERTY(QColor textColour READ textColour CONSTANT)
    Q_PROPERTY(QColor outlineColour READ outlineColour CONSTANT)
    Q_PROPERTY(QColor focusOutlineColour READ focusOutlineColour CONSTANT)
    Q_PROPERTY(QColor placeholderColour READ placeholderColour CONSTANT)

public:
    explicit PresetFileChooserItem(QQuickItem* parent = nullptr);
    QRectF pathRect() const;
    QRectF upRect() const;
    QRectF listRect() const;
    QRectF filenameRect() const;
    QRectF tagsRect() const;
    QRectF authorRect() const;
    QRectF packRect() const;
    QRectF saveRect() const;
    QRectF cancelRect() const;
    QRectF newFolderRect() const;
    QFont editorFont() const;
    QFont pathFont() const;
    int scrollbarWidth() const;
    QColor listOutlineColour() const;
    QColor windowColour() const;
    QColor editorColour() const;
    QColor textColour() const;
    QColor outlineColour() const;
    QColor focusOutlineColour() const;
    QColor placeholderColour() const;
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void layoutChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void refreshLayout();
    juce::Rectangle<int> inBrowser(const juce::Rectangle<int>& rect) const;

    PresetFileChooserPresentation::Style m_style;
    PresetFileChooserPresentation::Frame m_frame;
    FileBrowserPresentation::Frame m_browser;
    float m_headerBaseline {};
    NativeControlText::FittedText m_labels;
    NativeControlText::FittedText m_details;
};

}
