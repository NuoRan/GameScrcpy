import QtQuick

QtObject {
    property string key: ""
    property var item: null
    readonly property bool held: item !== null
    readonly property real x: item !== null ? item.x : 0
    readonly property real y: item !== null ? item.y : 0
    readonly property real width: item !== null ? item.width : 0
    readonly property real height: item !== null ? item.height : 0
    readonly property real inX: item !== null ? item.inX : 0
    readonly property real outX: item !== null ? item.outX : 0

    function anchorY(side: string, pin: string): real {
        return item !== null ? item.anchorY(side, pin) : 0
    }
}