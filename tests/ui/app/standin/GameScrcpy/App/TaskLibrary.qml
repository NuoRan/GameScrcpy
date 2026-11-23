pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property string clashText: "This task has both task.gsbp and task.ts. Choose one of them as its entry in the "
                               + "task settings."

    function setEntry(id, name) {
        calls = calls.concat([[id, name]])
        return true
    }

    function entryClashText() {
        return clashText
    }
}
