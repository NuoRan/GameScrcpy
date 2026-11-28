import QtQuick

QtObject {
    property var selected: []
    readonly property int count: selected.length
    readonly property bool selecting: selected.length > 0
    property string appSource: ""
    property bool canStartTask: false
    property bool canLaunchApp: false
    property bool canInstall: false
    property bool canPushFiles: false
    property bool canScreenshot: false
    property bool canApplyProfile: false
    property var jobs: []
    readonly property int running: 0
    property var calls: []

    function setSelected(serial, on) {
        const at = selected.indexOf(serial)
        if (on === (at >= 0))
            return
        const list = selected.slice()
        if (on)
            list.push(serial)
        else
            list.splice(at, 1)
        selected = list
    }

    function toggle(serial) {
        setSelected(serial, selected.indexOf(serial) < 0)
    }

    function clear() {
        if (selected.length === 0)
            return
        selected = []
    }

    function startTask(id, name) {
        calls = calls.concat([{ call: "startTask", id: id, name: name }])
    }

    function launchApp(packageName, label) {
        calls = calls.concat([{ call: "launchApp", packageName: packageName, label: label }])
    }

    function installApk(file) {
        calls = calls.concat([{ call: "installApk", file: file }])
    }

    function pushFiles(files) {
        calls = calls.concat([{ call: "pushFiles", files: files }])
    }

    function screenshot() {
        calls = calls.concat([{ call: "screenshot" }])
    }

    function applyProfile(profileId, profileName) {
        calls = calls.concat([{ call: "applyProfile", profileId: profileId, profileName: profileName }])
    }

    function clearFinished() {
        jobs = []
    }
}
