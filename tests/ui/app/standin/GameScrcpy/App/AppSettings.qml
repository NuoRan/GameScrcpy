pragma Singleton

import QtQuick

QtObject {
    property var values: ({})
    property var overrides: ({})
    property var deviceValues: ({})
    property var calls: []
    property int globalWrites: 0
    property int deviceWrites: 0

    property string saveProblem: ""
    property int retries: 0
    property bool toursQuiet: false
    property bool toursRunning: false
    property bool wholeTourRunning: false
    property var holding: []
    property var wholeHolding: []
    property bool welcomeTourDue: false
    property int welcomePostponed: 0

    function holdTour(tour, running, wholeApp) {
        holding = holding.filter(each => each !== tour)
        wholeHolding = wholeHolding.filter(each => each !== tour)
        if (running) {
            holding = holding.concat([tour])
            if (wholeApp === true)
                wholeHolding = wholeHolding.concat([tour])
        }
        toursRunning = holding.length > 0
        wholeTourRunning = wholeHolding.length > 0
    }
    property string palette: ""
    property bool systemReducedMotion: false
    property bool systemReducedTransparency: false

    function setValue(path, value) {
        return setValues({ [path]: value })
    }

    function setValues(values) {
        const next = Object.assign({}, this.values)
        for (const path of Object.keys(values))
            next[path] = values[path]
        this.values = next
        globalWrites += 1
        return true
    }

    function setDeviceValue(device, path, value) {
        return setDeviceValues(device, { [path]: value })
    }

    function setDeviceValues(device, values) {
        const devices = Object.assign({}, deviceValues)
        for (const path of Object.keys(values))
            devices[device + "/" + path] = values[path]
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

    function placeWindow(window, which) {
        calls = calls.concat([{ call: "placeWindow", which: which }])
        return false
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
