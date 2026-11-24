pragma Singleton

import QtQuick

QtObject {
    property bool toursQuiet: false
    property int toursRunning: 0
    property bool welcomeTourDue: false
    property var values: ({})

    function postponeWelcomeTour() {
        welcomeTourDue = false
    }

    function resetWelcomeTour() {
        welcomeTourDue = true
    }
}
