pragma Singleton

import QtQuick

QtObject {
    property var devices: []
    property var grants: ({})
    property var calls: []

    function deviceTitle(id) {
        const device = devices.find(entry => entry.id === id)
        return device !== undefined ? device.name : id
    }

    function forget(owner, id) {
        const owners = Object.assign({}, grants)
        owners[owner] = (owners[owner] ?? []).filter(device => device.id !== id)
        grants = owners
        calls = calls.concat([{ call: "forget", owner: owner, id: id }])
    }
}
