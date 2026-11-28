pragma Singleton

import QtQuick

QtObject {
    property bool searching: false
    property string query: ""
    property string device: ""
    property var hits: ({})
    property var entries: ({})
    property var taskRecordKeepDays: [7, 30, 90]
    property var extensionGroups: []
    property bool scopedState: false
    readonly property bool scoped: scopedState
    property string scopeDevice: ""
    property string scopeDeviceName: ""
    property var perDevicePages: []
    property var pageHits: ({})
    property var groupHits: ({})
    property var groups: [
        { name: "video", title: "Mirrored picture" }, { name: "window", title: "Mirror window" },
        { name: "audio", title: "Audio" }, { name: "input", title: "Keys and controls" },
        { name: "shortcuts", title: "Keyboard shortcuts" }, { name: "phone", title: "Phone and connection" },
        { name: "recording", title: "Recording and screenshots" }, { name: "ai", title: "AI assistant" },
        { name: "mcp", title: "MCP connection" }, { name: "appearance", title: "Appearance" },
        { name: "startup", title: "Startup and tray" }, { name: "extensions", title: "Extensions" },
        { name: "about", title: "About" }
    ]
    property var pageOverrides: ({})
    property var invalidOverrides: ({})
    property int hitCount: 0
    property var restored: []

    function restoreDefaults(paths, title) {
        restored = restored.concat([{ paths: paths, title: title }])
        return true
    }

    function enterGlobal() {
        if (!scopedState)
            return
        scopedState = false
        device = ""
        scopeChanged()
    }

    function enterDevice(id, name) {
        const named = id !== scopeDevice || name !== scopeDeviceName
        const wasScoped = scopedState
        scopeDevice = id
        scopeDeviceName = name
        scopedState = id !== ""
        device = scopedState ? id : ""
        if (named || scopedState !== wasScoped)
            scopeChanged()
        openRequested()
    }

    signal scopeChanged()
    signal openRequested()
}
