pragma Singleton

import QtQuick

QtObject {
    id: manager

    property var deviceOverrides: ({})
    property var calls: []
    property var taskRuns: []
    property var taskHistory: []
    property var onlineSerials: []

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
    property int mirroringCount: 0
    property var phones: []
    property var pictures: ({})
    property var linkFacts: ({})

    component Links: QtObject {
        property string deviceId
        property var facts: {
            const found = DeviceManager.pictures[deviceId]
            return found !== undefined ? found : ({})
        }
        readonly property var pictureChoices: facts.pictureChoices ?? []
        readonly property var touchChoices: facts.touchChoices ?? []
        readonly property var capture: facts.capture ?? ({})
        readonly property string note: facts.note ?? ""
    }

    component Backdrop: QtObject {
        property string serial
        readonly property url url: ""
        readonly property bool landscape: false
        readonly property bool canShoot: false
        readonly property bool shooting: false
    }

    property var backdrops: ({})

    function linkFactsOf(device) {
        if (device === "")
            return null
        let found = linkFacts[device]
        if (found === undefined) {
            found = linksComponent.createObject(manager, { deviceId: device })
            linkFacts[device] = found
        }
        return found
    }

    function backdropOf(serial) {
        if (serial === "")
            return null
        let found = backdrops[serial]
        if (found === undefined) {
            found = backdropComponent.createObject(manager, { serial: serial })
            backdrops[serial] = found
        }
        return found
    }

    readonly property Component linksComponent: Component {
        Links {}
    }

    readonly property Component backdropComponent: Component {
        Backdrop {}
    }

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

    property var videoProblems: ({})

    function videoProblem(deviceId) {
        return videoProblems[deviceId] ?? ""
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

    function editProfileAlone(id) {
        calls = calls.concat([{ call: "editProfileAlone", id: id }])
        return null
    }

    property bool profileEditorOpens: true
    property bool startsInTray: false

    function openProfileEditor(id) {
        calls = calls.concat([{ call: "openProfileEditor", id: id }])
        return profileEditorOpens
    }

    function pictureOfGame(package) {
        return ""
    }

    function gamePictureNote(package) {
        return ""
    }

    function stillOf(serial) {
        return ""
    }

    function recordingsOf(serial) {
        return null
    }

    function connectDevice(serial) {
        calls = calls.concat([{ call: "connectDevice", serial: serial }])
    }

    function connectWithoutWindow(serial) {
        calls = calls.concat([{ call: "connectWithoutWindow", serial: serial }])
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
    signal dataChanged()
}
