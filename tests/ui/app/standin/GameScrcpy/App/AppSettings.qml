pragma Singleton

import QtQuick

QtObject {
    property var values: ({})
    property var overrides: ({})
    property var deviceValues: ({})
    property int globalWrites: 0
    property int deviceWrites: 0

    property string saveProblem: ""
    property int retries: 0
    property bool toursQuiet: false
    property bool toursBusy: false
    property bool welcomeTourDue: false
    property int welcomePostponed: 0
    property string palette: ""
    property bool systemReducedMotion: false
    property bool systemReducedTransparency: false

    function setValue(path, value) {
        const next = Object.assign({}, values)
        next[path] = value
        values = next
        globalWrites += 1
        return true
    }

    function setDeviceValue(device, path, value) {
        const devices = Object.assign({}, deviceValues)
        devices[device + "/" + path] = value
        deviceValues = devices
        deviceWrites += 1
        return true
    }

    function resetDeviceValue(device, path) {
        const devices = Object.assign({}, deviceValues)
        delete devices[device + "/" + path]
        deviceValues = devices
        return true
    }

    function retrySave() {
        retries += 1
    }

    function tourSeen(key) {
        return false
    }

    function markTourSeen(key) {
    }

    function postponeWelcomeTour() {
        welcomePostponed += 1
        if (welcomePostponed >= 2)
            welcomeTourDue = false
    }

    function resetWelcomeTour() {
        welcomePostponed = 0
        welcomeTourDue = true
    }
}
