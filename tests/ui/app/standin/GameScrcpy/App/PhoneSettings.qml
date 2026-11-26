pragma Singleton

import QtQuick

QtObject {
    property var opened: []

    signal wanted(string deviceId, string name, string serial)

    function open(deviceId, name, serial) {
        opened = opened.concat([deviceId])
        wanted(deviceId, name, serial)
    }
}
