pragma Singleton

import QtQuick

QtObject {
    signal widgetLibraryWanted(string serial)

    function openWidgetLibrary(serial: string) {
        widgetLibraryWanted(serial)
    }
}
