pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: scaleOverlay
    required property var ticks
    property int horizontalY: 0
    readonly property int labelHeight: 10
    readonly property font labelFont: Qt.font({
        pixelSize: 8,
        hintingPreference: Font.PreferFullHinting
    })

    FontMetrics {
        id: metrics
        font: scaleOverlay.labelFont
    }

    readonly property var labels: {
        const shown = [];
        for (const tick of ticks) {
            const labelWidth = Math.ceil(metrics.advanceWidth(tick.text)) + 2;
            const rightAligned = tick.rightAligned === true;
            const x = Math.round(tick.x) + (rightAligned ? -labelWidth : 1);
            const y = tick.vertical === true ? Math.round(tick.y - labelHeight / 2) : horizontalY;
            if (x < 0 || y < 0 || x + labelWidth > width || y + labelHeight > height) {
                continue;
            }
            const overlaps = shown.some(label => x < label.x + label.width + 3
                && x + labelWidth + 3 > label.x && y < label.y + labelHeight + 2
                && y + labelHeight + 2 > label.y);
            if (!overlaps) {
                shown.push({ text: tick.text, x: x, y: y, width: labelWidth });
            }
        }
        return shown;
    }

    Repeater {
        model: scaleOverlay.labels
        delegate: Item {
            id: label
            required property var modelData
            x: modelData.x
            y: modelData.y
            width: modelData.width
            height: scaleOverlay.labelHeight

            NativeText {
                anchors.fill: parent
                text: label.modelData.text
                font: scaleOverlay.labelFont
                color: "#a0a0a0"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideNone
            }
        }
    }
}
