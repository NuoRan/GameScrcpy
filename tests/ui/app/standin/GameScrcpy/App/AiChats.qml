pragma Singleton

import QtQuick

QtObject {
    property var recent: []
    property var calls: []

    function openWindow() {
        calls = calls.concat([{ call: "openWindow" }])
    }

    function clearAll() {
        calls = calls.concat([{ call: "clearAll" }])
    }
}
