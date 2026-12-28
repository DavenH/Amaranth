#include <QPainter>

#include "PresetFileChooserItem.h"

namespace CycleQt {
namespace {

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

QColor nativeColour(juce::Colour value) {
    return QColor::fromRgba(value.getARGB());
}

}

PresetFileChooserItem::PresetFileChooserItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_style           (PresetFileChooserPresentation::style()) {
    setAcceptedMouseButtons(Qt::NoButton);
    setImplicitWidth(600);
    setImplicitHeight(500);
}

juce::Rectangle<int> PresetFileChooserItem::inBrowser(const juce::Rectangle<int>& bounds) const {
    return bounds.translated(m_frame.browser.getX(), m_frame.browser.getY());
}

QRectF PresetFileChooserItem::pathRect() const { return nativeRect(inBrowser(m_browser.path)); }
QRectF PresetFileChooserItem::upRect() const { return nativeRect(inBrowser(m_browser.up)); }
QRectF PresetFileChooserItem::listRect() const { return nativeRect(inBrowser(m_browser.list)); }
QRectF PresetFileChooserItem::filenameRect() const { return nativeRect(inBrowser(m_browser.filename)); }
QRectF PresetFileChooserItem::tagsRect() const { return nativeRect(m_frame.editors[0]); }
QRectF PresetFileChooserItem::authorRect() const { return nativeRect(m_frame.editors[1]); }
QRectF PresetFileChooserItem::packRect() const { return nativeRect(m_frame.editors[2]); }
QRectF PresetFileChooserItem::saveRect() const { return nativeRect(m_frame.accept); }
QRectF PresetFileChooserItem::cancelRect() const { return nativeRect(m_frame.cancel); }
QRectF PresetFileChooserItem::newFolderRect() const { return nativeRect(m_frame.newFolder); }
QColor PresetFileChooserItem::windowColour() const { return nativeColour(m_style.window); }
QColor PresetFileChooserItem::editorColour() const { return nativeColour(m_style.editorBackground); }
QColor PresetFileChooserItem::textColour() const { return nativeColour(m_style.text); }
QColor PresetFileChooserItem::outlineColour() const { return nativeColour(m_style.outline); }
QColor PresetFileChooserItem::focusOutlineColour() const { return nativeColour(m_style.focusOutline); }
QColor PresetFileChooserItem::placeholderColour() const { return nativeColour(m_style.placeholder); }

QFont PresetFileChooserItem::editorFont() const {
    return NativeControlText::qmlFont(NativeControlText::layout({}, m_style.editorHeight,
            NativeControlText::Face::DefaultSans).metrics);
}

QFont PresetFileChooserItem::pathFont() const {
    return NativeControlText::qmlFont(NativeControlText::layout({}, 15.f,
            NativeControlText::Face::DefaultSans).metrics);
}

int PresetFileChooserItem::scrollbarWidth() const {
    juce::LookAndFeel_V2 look;
    return look.getDefaultScrollbarWidth();
}

QColor PresetFileChooserItem::listOutlineColour() const {
    juce::LookAndFeel_V2 look;
    return nativeColour(look.findColour(juce::ListBox::outlineColourId));
}

void PresetFileChooserItem::refreshLayout() {
    if (width() <= 0 || height() <= 0) {
        m_frame = {};
        m_browser = {};
        m_headerBaseline = 0;
        update();
        Q_EMIT layoutChanged();
        return;
    }
    // Query the SDK's mature text layout for the original title and blank lines.
    juce::LookAndFeel_V2 look;
    juce::TextLayout header;
    const auto attributed = look.createFileChooserHeaderText("Save Preset", {});
    header.createLayout(attributed, float(width()) - 12.f);
    m_frame = PresetFileChooserPresentation::frame(int(width()), int(height()), header.getHeight());
    m_browser = FileBrowserPresentation::frame(m_frame.browser.getWidth(), m_frame.browser.getHeight());
    const auto origin = attributed.getJustification().appliedToRectangle(
            juce::Rectangle<float>(header.getWidth(), header.getHeight()), m_frame.header.toFloat()).getPosition();
    m_headerBaseline = origin.y + (header.getNumLines() > 0 ? header.getLine(0).lineOrigin.y : 0.f);
    update();
    Q_EMIT layoutChanged();
}

void PresetFileChooserItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void PresetFileChooserItem::paint(QPainter* painter) {
    painter->fillRect(boundingRect(), nativeColour(m_style.window));
    painter->fillRect(nativeRect(m_frame.browserBackground), nativeColour(m_style.browserBackground));
    const auto header = NativeControlText::layout(QStringLiteral("Save Preset"), 17.f,
            NativeControlText::Face::DefaultSansBold);
    NativeControlText::draw(*painter, header,
            { m_frame.header.getCentreX() - header.metrics.advance / 2, m_headerBaseline }, nativeColour(m_style.headerInk));
    m_details.drawAligned(*painter, QStringLiteral("Preset Details"), nativeRect(m_frame.detailsTitle),
            m_style.titleHeight, nativeColour(m_style.title), Qt::AlignHCenter, NativeControlText::Face::DefaultSansBold);
    const std::array<const char*, 3> labels { "Tags", "Author", "Pack" };
    for (std::size_t index = 0; index < labels.size(); ++index) {
        m_labels.draw(*painter, QString::fromLatin1(labels[index]), nativeRect(m_frame.labels[index].reduced(5, 1)),
                m_style.labelHeight, nativeColour(m_style.text), false, NativeControlText::Face::DefaultSans);
    }
    m_labels.draw(*painter, QStringLiteral("file:"), nativeRect(inBrowser(m_browser.fileLabel).reduced(5, 1)),
            m_style.labelHeight, nativeColour(m_style.text), false, NativeControlText::Face::DefaultSans);
}

}
