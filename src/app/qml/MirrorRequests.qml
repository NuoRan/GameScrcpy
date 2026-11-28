pragma Singleton

import QtQuick

QtObject {
    property string screen
    property string screenSerial
    property string words
    property bool screenAnnounced: false

    signal widgetLibraryWanted(string serial)

    function openWidgetLibrary(serial: string) {
        widgetLibraryWanted(serial)
    }

    function showScreen(serial: string, id: string) {
        screen = id
        screenSerial = serial
    }

    function announceScreen(item: Item, screen: string) {
        const window = item !== null ? item.Window.window : null
        if (screenAnnounced || window === null)
            return
        screenAnnounced = true
        const shown = () => {
            window.frameSwapped.disconnect(shown)
            console.info("mockup screen " + screen + " ready")
        }
        window.frameSwapped.connect(shown)
        window.update()
    }
}
