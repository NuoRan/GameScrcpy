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
    signal notify(string message, string tone)

    function restoreKeyDefault(path) {
        return true
    }

    function debug(on) {
    }

    function openKeyFile(control) {
        openKeyCalls = openKeyCalls.concat([control])
        if (keyFileProblem !== "")
            notify(keyFileProblem, "warn")
        return -1
    }

    function openFolder() {}
    function openExternal() {}
    function undo() {}
    function redo() {}
}
