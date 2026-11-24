pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property var taskRuns: []
    property var taskHistory: []

    function startTask(id, serial) {
        calls = calls.concat([{ call: "startTask", id: id, serial: serial }])
        return ""
    }

    function clearTaskHistory() {
        calls = calls.concat([{ call: "clearTaskHistory" }])
    }

    function mirrorPhone(serial) {
        return mirrors.find(mirror => mirror.serial === serial) ?? ({})
    }

    function phonesToRun(phones, serials) {
        return serials
    }
    property var mirrors: []
    property var hiddenCaptureCards: []
    property int linkRevision: 0
    property int mirroringCount: 0
    property var phones: []
    property var pictures: ({})

    property QtObject batch: QtObject {
        property bool selecting: false
        property var selected: []

        function setSelected(serial, chosen) {
            const list = selected.slice()
            const at = list.indexOf(serial)
            if (chosen && at < 0)
                list.push(serial)
            else if (!chosen && at >= 0)
                list.splice(at, 1)
            selected = list
        }
    }

    function phoneDetails(serial) {
        return phones.find(phone => phone.serial === serial) ?? ({})
    }

    function pictureAndTouch(device) {
        return pictures[device] ?? ({})
    }

    function noPictureLimits() {
        return []
    }

    function unhideCaptureDevice(serial) {
        calls = calls.concat([{ call: "unhideCaptureDevice", serial: serial }])
    }

    function phonesForCapture(serial) {
        return []
    }

    function stopTask(id, serial) {
        calls = calls.concat([{ call: "stopTask", id: id, serial: serial }])
    }

    function openTaskLogic(id) {
        calls = calls.concat([{ call: "openTaskLogic", id: id }])
        return ""
    }

    function editProfile(serial, id) {
        return false
    }

    function connectDevice(serial) {
        calls = calls.concat([{ call: "connectDevice", serial: serial }])
    }

    function chooseLink(serial) {
        calls = calls.concat([{ call: "chooseLink", serial: serial }])
    }

    function setTransport(serial, transport) {
        calls = calls.concat([{ call: "setTransport", serial: serial, transport: transport }])
    }

    function runDeviceAction(serial, action) {
        calls = calls.concat([{ call: "runDeviceAction", serial: serial, action: action }])
    }

    function hideCaptureCard(serial) {
        calls = calls.concat([{ call: "hideCaptureCard", serial: serial }])
    }

    function hideCaptureDevice(serial) {
        calls = calls.concat([{ call: "hideCaptureDevice", serial: serial }])
    }

    signal detailsChanged()
}
