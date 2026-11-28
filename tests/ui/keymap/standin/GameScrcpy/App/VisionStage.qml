import QtQuick

Item {
    property var bench: null
    property bool barShown: true
    property bool undoKeys: true
    property real zoom: 1
    readonly property var zoomSteps: [0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4]

    signal notice(string text, string tone)
    signal saveWanted()

    function zoomStep(direction) {
        const at = zoomSteps.indexOf(zoom)
        zoom = zoomSteps[Math.max(0, Math.min(zoomSteps.length - 1, at + direction))]
    }

    function zoomTo(value) {
        zoom = value
    }

    objectName: "visionStage"
}
