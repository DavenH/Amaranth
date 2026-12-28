#pragma once

#include <optional>

#include <QVariantMap>

#include <App/MeshLibrary.h>

namespace CycleQt::LayerTargetValues {

inline QVariantMap encode(const MeshLibrary::LayerTarget& target) {
    if (target.group < 0 || target.layer < 0) {
        return {};
    }
    // Opaque decimal strings preserve all 64 bits through QML.
    return { { "generation", QString::number(qulonglong(target.generation)) },
             { "slot", QString::number(qulonglong(target.slot)) },
             { "group", target.group }, { "layer", target.layer } };
}

inline std::optional<MeshLibrary::LayerTarget> decode(const QVariantMap& values) {
    for (const auto* key : { "generation", "slot", "group", "layer" }) {
        if (!values.contains(QString::fromUtf8(key))) {
            return {};
        }
    }
    bool generationValid;
    bool slotValid;
    bool groupValid;
    bool layerValid;
    MeshLibrary::LayerTarget target;
    target.generation = values.value("generation").toULongLong(&generationValid);
    target.slot = values.value("slot").toULongLong(&slotValid);
    target.group = values.value("group").toInt(&groupValid);
    target.layer = values.value("layer").toInt(&layerValid);
    return generationValid && slotValid && groupValid && layerValid
            ? std::optional<MeshLibrary::LayerTarget>(target) : std::nullopt;
}

}
