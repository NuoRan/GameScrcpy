pragma Singleton

import QtQuick

QtObject {
    property bool toursQuiet: false
    property bool toursBusy: false
    property bool welcomeTourDue: false
    property var values: ({})

    function postponeWelcomeTour() {
        welcomeTourDue = false
    }

    function resetWelcomeTour() {
        welcomeTourDue = true
    }
}
