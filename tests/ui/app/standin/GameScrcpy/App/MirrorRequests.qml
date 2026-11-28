pragma Singleton

import QtQuick

QtObject {
    property var asked: []
    property var announced: []
    property string screen
    property string screenSerial
    property string words
    property bool screenAnnounced: false

    signal widgetLibraryWanted(string serial)

    function openWidgetLibrary(serial) {
        asked = asked.concat([serial])
        widgetLibraryWanted(serial)
    }

    function showScreen(serial, id) {
        screen = id
        screenSerial = serial
    }

    function announceScreen(window, screen) {
        announced = announced.concat([screen])
    }
}
