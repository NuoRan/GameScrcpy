import QtQuick

QtObject {
    property bool dirty: false
    property int dirtyCount: 0
    property bool debugging: false
    property bool debugReady: true
    property string runNote: ""
    property var files: []
    property string currentPath: ""
    property int current: -1
    property var openKeyCalls: []
    property string keyFileProblem: ""

    signal currentChanged()

    function restoreKeyDefault(path) {
        return true
    }

    function debug(on) {
    }

    function openKeyFile(control) {
        openKeyCalls = openKeyCalls.concat([control])
        return -1
    }

    function openKeyFileProblem() {
        return keyFileProblem
    }

    function openFolder() {}
    function openExternal() {}
    function undo() {}
    function redo() {}
}
