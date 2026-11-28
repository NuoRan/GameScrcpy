pragma Singleton

import QtQuick

QtObject {
    property string serial
    property string phoneName: ""
    property bool loading: false
    property bool ready: false
    property bool canInstall: false
    property bool needsMirror: false
    property bool independentDisplays: false
    property string problem
    property bool canRetry: false
    property int total: 0
    property int games: 0
    property int systemApps: 0
    property string query
    property int filter: 0
    property string current
    property var currentApp: ({})
    property bool selecting: false
    property int checkedCount: 0
    property var eligible: ({})
    property bool busy: false
    property string activity
    property var apps: []

    signal reported(string text, string tone)

    property var calls: []

    function openFor(serial, target) {
        calls = calls.concat([{ call: "openFor", serial: serial, target: target }])
    }

    function close() {
        calls = calls.concat([{ call: "close" }])
    }

    function reload() {
        calls = calls.concat([{ call: "reload" }])
    }

    function launch(packageName, independent) {
        calls = calls.concat([{ call: "launch", package: packageName, independent: independent }])
    }

    function openDesktop() {
    }

    function copyPackage(packageName) {
    }

    function toggleChecked(packageName) {
        calls = calls.concat([{ call: "toggleChecked", package: packageName }])
    }

    function checkAll() {
    }

    function clearChecked() {
    }

    function plan(action, batch) {
        return ({})
    }

    function run(action, packages) {
        return 0
    }

    function install(files) {
        calls = calls.concat([{ call: "install", count: files.length }])
        return 0
    }
}
