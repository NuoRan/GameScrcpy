import QtQuick

QtObject {
    property var window: null
    property Item titleBar: null
    property Item minimizeButton: null
    property Item maximizeButton: null
    property Item closeButton: null
    property bool darkMode: true

    function attach() {
        return true
    }

    function setHitTestVisible(item, visible) {
    }
}
