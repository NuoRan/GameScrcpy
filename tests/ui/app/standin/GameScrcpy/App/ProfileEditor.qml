import QtQuick

QtObject {
    property int gestures: 0

    function inputOfKey(nativeScanCode, modifiers) {
        return "Key" + nativeScanCode
    }

    function inputOfMouse(button, modifiers) {
        return "Mouse" + button
    }

    function inputOfWheel(dx, dy, modifiers) {
        return "Wheel"
    }

    function beginGesture() {
    }

    function endGesture() {
        gestures += 1
    }
}
