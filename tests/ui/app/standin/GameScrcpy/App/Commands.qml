pragma Singleton

import QtQuick

QtObject {
    property var calls: []

    function trigger(id, target) {
        calls = calls.concat([[id, target]])
    }
}
