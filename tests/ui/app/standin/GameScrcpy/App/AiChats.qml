pragma Singleton

import QtQuick

QtObject {
    property var recent: []
    property var calls: []
    property string current: ""
    property bool windowOpen: false
    property string problem: ""
    property string removeProblem: ""
    property string clearProblem: ""
    property var lastContext: ({})
    property int menuShown: 20
    readonly property var conversation: AiConversation

    function openWindow() {
        calls = calls.concat([{ call: "openWindow" }])
        windowOpen = true
    }

    function newConversation() {
        calls = calls.concat([{ call: "newConversation" }])
        current = ""
    }

    function open(id) {
        calls = calls.concat([{ call: "open", id: id }])
        current = id
        return true
    }

    function remove(id) {
        calls = calls.concat([{ call: "remove", id: id }])
        return removeProblem
    }

    function clearAll() {
        calls = calls.concat([{ call: "clearAll" }])
        return clearProblem
    }

    function send(text, context) {
        calls = calls.concat([{ call: "send", text: text }])
        lastContext = context
        return true
    }

    function noteContext(context) {
        lastContext = context
    }
}
