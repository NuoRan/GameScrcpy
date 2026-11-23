pragma Singleton

import QtQuick

QtObject {
    property string location: ""
    property url locationUrl: ""

    function ensureLocation() {
        return location
    }

    function folderOf(folder) {
        return String(folder).replace(/^(file:\/\/\/)/, "")
    }
}
