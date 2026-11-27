pragma Singleton

import QtQuick

QtObject {
    property bool searching: false
    property string query: ""
    property string device: ""
    property var hits: ({})
    property var entries: ({})
    property var extensionGroups: []
    property bool scopedState: false
    readonly property bool scoped: scopedState
    property string scopeDevice: ""
    property string scopeDeviceName: ""
    property var perDevicePages: []
    property var pageHits: ({})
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
