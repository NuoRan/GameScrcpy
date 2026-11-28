import QtQuick

Item {
    property var editor: null
    property var row: null
    property string iconName: ""
    property string typeText: ""
    property string typeHint: ""

    signal finished()
    signal opened(string ref)
    signal logicRequested(string id)
}
