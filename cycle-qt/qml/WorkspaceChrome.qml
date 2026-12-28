import QtQuick
import Cycle.Native 1.0

Item {
    id: workspace
    objectName: "originalWorkspaceChrome"
    required property CycleLayoutItem model
    signal feedback(string text, var hints)
    z: -1

    WorkspaceChromeItem {
        anchors.fill: parent
        model: workspace.model
        z: -1
    }

    // A visual sibling escapes the chrome root's stacking order without covering panels.
    Item {
        parent: workspace.parent
        anchors.fill: workspace
        visible: workspace.visible
        enabled: workspace.enabled
        opacity: workspace.opacity
        z: 100

        Repeater {
            model: workspace.model ? workspace.model.splitterCount : 0

            delegate: WorkspaceSplitterItem {
                required property int index
                objectName: "workspaceSplitter" + index
                model: workspace.model
                splitterId: index
                readonly property rect bounds: {
                    if (!workspace.model) {
                        return Qt.rect(0, 0, 0, 0);
                    }
                    const revision = workspace.model.layoutRevision;
                    return workspace.model.splitterBounds(splitterId);
                }
                x: bounds.x
                y: bounds.y
                width: Math.max(0, bounds.width)
                height: Math.max(0, bounds.height)
                visible: bounds.width > 0 && bounds.height > 0
                z: 100

                onFeedback: function(text) {
                    workspace.feedback(text, {
                        keys: "", left: true, right: false, scroll: false, middle: false
                    });
                }
            }
        }
    }
}
