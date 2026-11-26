pragma Singleton

import QtQuick

QtObject {
    property bool ready: false
    property string missing: ""
    property string state: "idle"
    property string problem: ""
    property var preview: ({})
    property var calls: []

    function configure(service, address, key, model) {
        calls = calls.concat([{ call: "configure", service: service, address: address, key: key, model: model }])
        return model !== ""
    }

    function draft(description, name, app, portrait) {
        calls = calls.concat([{ call: "draft", description: description, name: name, app: app,
                                portrait: portrait }])
        state = "running"
        return true
    }

    function cancel() {
        calls = calls.concat([{ call: "cancel" }])
        state = "idle"
    }

    function adopt() {
        calls = calls.concat([{ call: "adopt" }])
        preview = {}
        state = "idle"
        return "drafted"
    }

    function discard() {
        calls = calls.concat([{ call: "discard" }])
        preview = {}
        state = "idle"
    }
}