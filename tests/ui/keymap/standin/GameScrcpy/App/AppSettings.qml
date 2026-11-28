pragma Singleton

import QtQuick

QtObject {
    property bool toursQuiet: false
    property bool toursRunning: false
    property bool wholeTourRunning: false
    property bool welcomeTourDue: false
    property var values: ({ "keymap.hintOpacity": 70 })

    function postponeWelcomeTour() {
        welcomeTourDue = false
    }

    function resetWelcomeTour() {
        welcomeTourDue = true
    }
}
