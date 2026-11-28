pragma Singleton

import QtQuick

QtObject {
    property var entries: []
    property var calls: []
    property string renameProblem: ""

    function rename(id, name) {
        calls = calls.concat([{ call: "rename", id: id, name: name }])
        return renameProblem === ""
    }

    function lastRenameProblem() {
        return renameProblem
    }

    function setApp(id, app) {
        calls = calls.concat([{ call: "setApp", id: id, app: app }])
        return true
    }
}
