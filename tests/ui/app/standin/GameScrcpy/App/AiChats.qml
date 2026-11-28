pragma Singleton

import QtQuick

QtObject {
    signal toggleRequested()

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

    function search(query) {
        const needle = String(query).toLowerCase()
        return recent.filter(entry => String(entry.title).toLowerCase().indexOf(needle) >= 0)
                     .map(entry => ({ id: entry.id, title: entry.title, updated: entry.updated, titleHit: true,
                                     hits: 1, line: "" }))
    }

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

    function clearAllWithUndo() {
        calls = calls.concat([{ call: "clearAllWithUndo" }])
        problem = clearProblem
        return clearProblem === "" ? ({ undo: "chats-1", count: recent.length, ids: [] }) : ({})
    }

    function undoClearAll(undoId) {
        calls = calls.concat([{ call: "undoClearAll", undo: undoId }])
        return ""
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
