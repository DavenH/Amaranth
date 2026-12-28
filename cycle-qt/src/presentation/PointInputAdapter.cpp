#include <QImage>
#include <QGuiApplication>
#include <QPixmap>

#include <App/AuthoringToolState.h>
#include <UI/Presentation/AuthoringToolPresentation.h>

#include "PointInputAdapter.h"
#include "QtInputModifiers.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {
namespace {

using CursorKind = SelectionCursorPresentation::Kind;

QCursor assetCursor(CursorKind kind) {
    static const QImage atlas(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"));
    const auto descriptor = *SelectionCursorPresentation::sprite(kind);
    const auto& rect = descriptor.atlas;
    return QCursor(QPixmap::fromImage(atlas.copy(rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight())),
                   descriptor.hotspot.x, descriptor.hotspot.y);
}

}

QCursor pointInputCursor(CursorKind kind) {
    static const QCursor cross = assetCursor(CursorKind::Cross);
    static const QCursor add = assetCursor(CursorKind::BoxAdd);
    static const QCursor subtract = assetCursor(CursorKind::BoxSubtract);
    static const QCursor pencil = assetCursor(CursorKind::Pencil);
    static const QCursor pencilEdit = assetCursor(CursorKind::PencilEdit);
    static const QCursor unavailable = assetCursor(CursorKind::NotApplicable);
    switch (kind) {
        case CursorKind::Cross:        return cross;
        case CursorKind::BoxAdd:       return add;
        case CursorKind::BoxSubtract:  return subtract;
        case CursorKind::Pencil:       return pencil;
        case CursorKind::PencilEdit:   return pencilEdit;
        case CursorKind::HResize:      return QCursor(Qt::SizeHorCursor);
        case CursorKind::VResize:      return QCursor(Qt::SizeVerCursor);
        case CursorKind::Move:         return QCursor(Qt::SizeAllCursor);
        case CursorKind::DraggingHand: return QCursor(Qt::ClosedHandCursor);
        case CursorKind::Hidden:       return QCursor(Qt::BlankCursor);
        case CursorKind::NotApplicable: return unavailable;
    }
    return cross;
}

std::optional<int> pointInputTool(int key, Qt::KeyboardModifiers modifiers, int currentTool) {
    if (modifiers != Qt::NoModifier) {
        return std::nullopt;
    }
    const auto* command = AuthoringToolPresentation::shortcut(juce::KeyPress(key, qtInputModifiers(modifiers), 0));
    if (command == nullptr) {
        return std::nullopt;
    }
    if (command->action == AuthoringToolPresentation::Action::Cycle) {
        return currentTool >= 0 ? std::optional<int>(AuthoringToolState::nextTool(currentTool)) : std::nullopt;
    }
    return command->tool;
}

std::optional<PointInteractionContext> pointInputContext(
        WaveformViewportModel* viewport, const QPointF& position,
        Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers) {
    const auto view = viewport ? viewport->snapshot() : nullptr;
    if (!view || view->bounds.width <= 0 || view->bounds.height <= 0) {
        return std::nullopt;
    }
    PointInteractionContext result;
    result.bounds = view->bounds;
    result.zoom = view->zoom;
    const auto grid = viewport->minorGridLineCounts();
    result.minorX = grid.width();
    result.minorY = grid.height();
    result.pointer.localPosition = { float(position.x()), float(position.y()) };
    result.pointer.bounds = { 0.f, 0.f, float(view->bounds.width), float(view->bounds.height) };
    result.pointer.modifiers = qtInputModifiers(modifiers, buttons);
    result.pointer.leftButtonDown = buttons.testFlag(Qt::LeftButton);
    result.pointer.rightButtonDown = buttons.testFlag(Qt::RightButton);
    result.pointer.middleButtonDown = buttons.testFlag(Qt::MiddleButton);
    result.pointer.clickCount = 1;
    const auto currentKeys = qobject_cast<QGuiApplication*>(QCoreApplication::instance())
            ? QGuiApplication::queryKeyboardModifiers() : Qt::NoModifier;
    result.snapModifiers = qtInputModifiers(currentKeys);
    return result;
}

}
