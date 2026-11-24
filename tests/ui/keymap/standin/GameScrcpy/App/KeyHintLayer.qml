import QtQuick

Item {
    property var hints: []
    property var chosen: []
    property rect picture: Qt.rect(0, 0, 0, 0)
    property bool shown: true
    property bool marks: true
    property bool names: true
    property real restingOpacity: 1
    property bool intro: false

    function conflictColor(group) { return "transparent" }
}
