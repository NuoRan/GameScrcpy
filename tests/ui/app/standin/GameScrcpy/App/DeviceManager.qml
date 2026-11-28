pragma Singleton

import QtQuick

QtObject {
    id: manager

    property var deviceOverrides: ({})
    property var calls: []
    property var taskRuns: []
    property var taskHistory: []
    property var onlineSerials: []
    property var leadDevice: ({})
    property bool adbReady: false
    property string setupProblem: ""
    property string setupAction: ""
    property string setupDetail: ""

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
    property int deviceCount: 0
    property bool adbReady: false
    property string setupProblem: ""
    property string setupAction: ""
    property string setupDetail: ""
    property bool canRetryAdb: false
    property string captureDevicesProblem: ""
    property string renderNotice: ""
    property string renderDetail: ""
    property int usbCandidates: 0
    property var otherVideoDevices: []
    property string serial: ""
    property string name: ""
    property string pill: ""
    property string tone: ""
    property bool connected: false
    property var capture: ({})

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

    component Picture: QtObject {
        property string serial
        property var image: null
        property bool hasImage: false
        property size size: Qt.size(0, 0)
    }

    property var pictures: ({})

    function pictureOf(serial) {
        if (serial === "")
            return null
        let found = pictures[serial]
        if (found === undefined) {
            found = pictureComponent.createObject(manager, { serial: serial })
            pictures[serial] = found
        }
        return found
    }

    readonly property Component pictureComponent: Component {
        Picture {}
    }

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

    property DeviceBatch batch: DeviceBatch {}
    property ListModel sorted: ListModel {}
    property var settingRowsStore: ({})
    property var settingFactsStore: ({})

    function settingsOf(deviceId) {
        let found = settingRowsStore[deviceId]
        if (found === undefined) {
            found = rowsComponent.createObject(manager, { deviceId: deviceId })
            settingRowsStore[deviceId] = found
        }
        return found
    }

    function settingFactsOf(deviceId) {
        let found = settingFactsStore[deviceId]
        if (found === undefined) {
            found = factsComponent.createObject(manager, { deviceId: deviceId })
            settingFactsStore[deviceId] = found
        }
        return found
    }

    function switchTransport(serial, transport) {
        calls = calls.concat([{ call: "switchTransport", serial: serial, transport: transport }])
    }

    property var syncCandidateList: []
    property var syncOptionMap: ({ syncing: false, touches: true, keys: true })

    function syncOptions(master) {
        return syncOptionMap
    }

    function syncCandidates(master) {
        return syncCandidateList
    }

    function setSyncFollowers(master, followers) {
        calls = calls.concat([{ call: "setSyncFollowers", master: master, followers: followers }])
        return ""
    }

    function setSyncActions(master, touches, keys) {
        calls = calls.concat([{ call: "setSyncActions", master: master, touches: touches, keys: keys }])
        return ""
    }

    function stopSync(master) {
        calls = calls.concat([{ call: "stopSync", master: master }])
    }

    readonly property Component rowsComponent: Component {
        SettingRows {}
    }

    readonly property Component factsComponent: Component {
        SettingFacts {}
    }

    component SettingRows: QtObject {
        property string deviceId
        readonly property int ownCount: 0

        function resetToGlobal(path) {
            return ({})
        }

        function resetAllToGlobal() {
            return ({})
        }

        function restoreAll(snapshot) {
            return true
        }
    }

    component SettingFacts: QtObject {
        property string deviceId
        readonly property bool connected: false
        readonly property int screenWidth: 0
        readonly property int screenHeight: 0
        readonly property int videoWidth: 0
        readonly property int videoHeight: 0
        readonly property double refreshHz: 0
        readonly property var codecs: []

        function factFor(path) {
            return ""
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

    function openTaskStep(runId) {
        calls = calls.concat([{ call: "openTaskStep", runId: runId }])
        return ""
    }

    function editProfile(serial, id) {
        return false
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

    function hostOf(serial) {
        return serial
    }

    function notifyMain(title, text) {
        calls = calls.concat([{ call: "notifyMain", title: title, text: text }])
    }

    function showCaptureCard(serial) {
        calls = calls.concat([{ call: "showCaptureCard", serial: serial }])
    }

    function suggestPhoneForCapture(serial) {
        return 0
    }

    function assignCapture(captureSerial, phoneDeviceId) {
        calls = calls.concat([{ call: "assignCapture", captureSerial: captureSerial, phoneDeviceId: phoneDeviceId }])
        return ""
    }

    signal detailsChanged()
    signal dataChanged()
}
