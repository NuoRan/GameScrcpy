import QtQuick

QtObject {
    property bool dirty: false
    property int dirtyCount: 0
    property bool debugging: false
    property bool debugReady: true
    property string runNote: ""

    function openFolder() {}
    function openExternal() {}
    function undo() {}
    function redo() {}
}
