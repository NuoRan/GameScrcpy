pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property int keepDays: 30
    property string lastProblem: ""
    property string lastProblemDetail: ""
    readonly property int count: items.count
    readonly property ListModel items: ListModel {}

    signal restored(string path)
    signal changed()

    function restore(id) {
        calls = calls.concat([{ call: "restore", id: id }])
        return ""
    }

    function empty() {
        calls = calls.concat([{ call: "empty" }])
        items.clear()
        return ""
    }

    function reload() {
    }

    function purge() {
        return 0
    }
}
