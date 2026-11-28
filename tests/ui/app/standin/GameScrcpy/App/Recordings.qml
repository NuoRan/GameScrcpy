pragma Singleton

import QtQuick

QtObject {
    property string location: ""
    property url locationUrl: ""
    property var exporters: []

    signal recordingsListed(int ticket, var recordings)

    function showInFolder(path) {
    }

    function moveToTrash(folder) {
        return ""
    }

    function exportWith(folder, serial, exporter, target) {
    }

    function ensureLocation() {
        return location
    }

    function folderOf(folder) {
        return String(folder).replace(/^(file:\/\/\/)/, "")
    }
}
