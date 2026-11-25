pragma Singleton

import QtQuick

QtObject {
    property string problem: ""
    property string problemDetail: ""
    property var connected: []
    property var clients: []
    property var allowedNow: []
    property var calls: []
    property string approval: ""
    property var confirmation: ({})

    function revoke(client) {
        clients = clients.filter(name => name !== client)
        calls = calls.concat([{ call: "revoke", client: client }])
    }

    function endAllowed(client, key) {
        calls = calls.concat([{ call: "endAllowed", client: client, key: key }])
    }

    function copyConfiguration() {
        calls = calls.concat([{ call: "copyConfiguration" }])
        return true
    }

    function installSkill() {
        calls = calls.concat([{ call: "installSkill" }])
        return ""
    }

    function copySkill() {
        calls = calls.concat([{ call: "copySkill" }])
        return true
    }
}
