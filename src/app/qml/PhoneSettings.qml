pragma Singleton

import QtQuick

QtObject {
    signal wanted(string deviceId, string name, string serial)

    function open(deviceId: string, name: string, serial: string) {
        wanted(deviceId, name, serial)
    }
}
