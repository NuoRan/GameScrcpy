pragma Singleton

import QtQuick

QtObject {
    property var entries: []
    property var values: ({})
    property var overrides: ({})
    property var themes: []
    property var touchMethods: []
    property var addOns: ({})
    property string addOnProblem: ""

    function setValue(path, value) {
        const next = Object.assign({}, values)
        next[path] = value
        values = next
        return true
    }

    function setDeviceValue(device, path, value) {
        const devices = Object.assign({}, overrides)
        const own = Object.assign({}, devices[device] ?? ({}))
        own[path] = value
        devices[device] = own
        overrides = devices
        return true
    }

    function resetDeviceValue(device, path) {
        const devices = Object.assign({}, overrides)
        const own = Object.assign({}, devices[device] ?? ({}))
        delete own[path]
        devices[device] = own
        overrides = devices
        return true
    }

    function setGlobalAddOn(id, name, on) {
    }

    function setGlobalAddOnParam(id, name, key, value) {
    }

    function reportAddOnProblem(problem) {
        addOnProblem = problem
    }
}
