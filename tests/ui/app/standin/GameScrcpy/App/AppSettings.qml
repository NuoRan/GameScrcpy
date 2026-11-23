pragma Singleton

import QtQuick

QtObject {
    property string saveProblem: ""
    property int retries: 0
    property bool toursQuiet: false
    property var values: ({})
    property var overrides: ({})

    function retrySave() {
        retries += 1
    }

    function tourSeen(key) {
        return false
    }

    function markTourSeen(key) {
    }
}
