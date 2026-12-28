#pragma once

#include <optional>

#include <QCursor>
#include <QPointF>

#include <UI/Presentation/SelectionCursorPresentation.h>

#include "../domain/PointInteractionContext.h"

namespace CycleQt {

class WaveformViewportModel;

QCursor pointInputCursor(SelectionCursorPresentation::Kind kind);
std::optional<int> pointInputTool(int key, Qt::KeyboardModifiers modifiers, int currentTool);
std::optional<PointInteractionContext> pointInputContext(
        WaveformViewportModel* viewport, const QPointF& position,
        Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers);

}
