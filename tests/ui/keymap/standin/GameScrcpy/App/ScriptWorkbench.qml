import QtQuick

QtObject {
    property bool dirty: false
    property int dirtyCount: 0
    property bool debugging: false
    property bool debugReady: true
    property string runNote: ""
    property var files: []
    property string currentPath: ""

    signal currentChanged()

    function restoreKeyDefault(path) {
        return true
    }

    function openFolder() {}
    function openExternal() {}
    function undo() {}
    function redo() {}
}
