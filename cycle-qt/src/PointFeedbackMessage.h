#pragma once

#include <optional>

#include <QString>
#include <QVariantMap>

#include <UI/IConsole.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>

#include "domain/PointPointerFeedback.h"

namespace CycleQt {

struct PointFeedbackMessage {
    QString text;
    int priority { IConsole::DefaultPriority };
    QVariant hints;
    std::uint64_t sequence {};

    bool matches(const PointPointerFeedback& pointer) const {
        return pointer.admitted && pointer.sequence == sequence;
    }
};

template<typename Coordinates>
std::optional<PointFeedbackMessage> pointFeedbackMessage(const PointPointerFeedback& pointer,
        std::uint64_t sequence, bool enabled, Coordinates coordinates) {
    if (!enabled || !pointer.admitted || pointer.sequence != sequence) {
        return std::nullopt;
    }
    if (!pointer.selectionInterior) {
        return PointFeedbackMessage { QString::fromUtf8(coordinates().toRawUTF8()),
                IConsole::DefaultPriority, {}, sequence };
    }
    const auto feedback = SelectionOverlayPresentation::interiorFeedback();
    const QVariantMap hints { { "keys", QString::fromUtf8(feedback.keys.toRawUTF8()) },
            { "left", feedback.usage.left }, { "right", feedback.usage.right },
            { "scroll", feedback.usage.scroll }, { "middle", feedback.usage.middle } };
    return PointFeedbackMessage { QString::fromUtf8(feedback.text.toRawUTF8()), feedback.priority, hints, sequence };
}

}
