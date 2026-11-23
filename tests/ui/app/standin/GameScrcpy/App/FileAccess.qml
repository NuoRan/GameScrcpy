pragma Singleton

import QtQuick

QtObject {
    property var folders: ({})
    property var calls: []

    function forgetFolder(owner, name) {
        const owners = Object.assign({}, folders)
        owners[owner] = (owners[owner] ?? []).filter(folder => folder.name !== name)
        folders = owners
        calls = calls.concat([{ call: "forgetFolder", owner: owner, name: name }])
    }
}
