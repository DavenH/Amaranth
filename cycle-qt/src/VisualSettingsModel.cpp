#include <QRect>
#include <QStringList>
#include <QVariantList>

#include <App/CycleEngineBootstrap.h>
#include <UI/Presentation/SettingsPresentation.h>
#include <UI/Presentation/VisualSettingsPresentation.h>

#include "VisualSettingsModel.h"

namespace CycleQt {
namespace {

QRect rect(const juce::Rectangle<int>& bounds) {
    return { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() };
}

}

VisualSettingsModel::VisualSettingsModel(CycleEngineBootstrap& engine, QObject* parent) :
        QObject   (parent)
    ,   m_options (engine.repository()) {
    refresh();
}

QVariantMap VisualSettingsModel::windowFacts() {
    namespace Presentation = SettingsPresentation;
    return { { "minimumWidth", Presentation::minimumWidth }, { "minimumHeight", Presentation::minimumHeight },
             { "tabDepth", Presentation::tabDepth } };
}

QVariantMap VisualSettingsModel::captions() {
    namespace Presentation = VisualSettingsPresentation;
    QStringList labels;
    for (const auto* text : Presentation::labels) {
        labels.append(QString::fromUtf8(text));
    }
    return { { "tab", QString::fromUtf8(Presentation::tabLabel) },
             { "editing", QString::fromUtf8(Presentation::editingTitle) },
             { "input", QString::fromUtf8(Presentation::inputTitle) }, { "labels", labels } };
}

int VisualSettingsModel::minimumContentHeight() {
    return VisualSettingsPresentation::minimumContentHeight;
}

QVariantMap VisualSettingsModel::layout(int width, int height) {
    namespace Presentation = VisualSettingsPresentation;
    const auto frame = Presentation::layout({ 0, 0, width, height });
    QVariantList controls;
    for (const auto& bounds : frame.controls) {
        controls.append(rect(bounds));
    }
    return { { "editing", rect(frame.editing) }, { "input", rect(frame.input) }, { "controls", controls },
             { "tick", QRectF(frame.tick.getX(), frame.tick.getY(), frame.tick.getWidth(), frame.tick.getHeight()) },
             { "textInset", frame.textInset } };
}

void VisualSettingsModel::refresh() {
    const auto facts = m_options.facts();
    if (facts == m_facts) {
        return;
    }
    m_facts = facts;
    Q_EMIT changed();
}

void VisualSettingsModel::setSnapToGrid(bool checked) {
    m_options.setSnapToGrid(checked);
    refresh();
}

void VisualSettingsModel::setPreventLineCollisions(bool checked) {
    m_options.setPreventLineCollisions(checked);
    refresh();
}

void VisualSettingsModel::setUpdateGraphicsDuringDrags(bool checked) {
    m_options.setUpdateGraphicsDuringDrags(checked);
    refresh();
}

void VisualSettingsModel::setSelectWithRightClick(bool checked) {
    m_options.setSelectWithRightClick(checked);
    refresh();
}

void VisualSettingsModel::setNativeFileDialogs(bool checked) {
    m_options.setNativeFileDialogs(checked);
    refresh();
}

bool VisualSettingsModel::useNativeChooser(bool forDirectory) const {
    return m_options.useNativeChooser(forDirectory);
}

}
