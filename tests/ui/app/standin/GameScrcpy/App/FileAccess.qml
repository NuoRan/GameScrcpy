pragma Singleton

import QtQuick

QtObject {
    property var folders: ({})
    property var prompt: ({})
    property var calls: []

    signal promptChanged()

    function choose(ticket, fileOrUrl) {
        calls = calls.concat([{ call: "choose", ticket: ticket, fileOrUrl: fileOrUrl }])
    }

    function cancelPrompt(ticket) {
        calls = calls.concat([{ call: "cancelPrompt", ticket: ticket }])
    }

    function forgetFolder(owner, name) {
        const owners = Object.assign({}, folders)
        owners[owner] = (folders[owner] ?? []).filter(folder => folder.name !== name)
        folders = owners
        calls = calls.concat([{ call: "forgetFolder", owner: owner, name: name }])
    }
}
