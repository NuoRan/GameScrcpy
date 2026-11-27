pragma Singleton

import QtQuick

QtObject {
    property var asked: []

    signal widgetLibraryWanted(string serial)

    function openWidgetLibrary(serial) {
        asked = asked.concat([serial])
        widgetLibraryWanted(serial)
    }
}
