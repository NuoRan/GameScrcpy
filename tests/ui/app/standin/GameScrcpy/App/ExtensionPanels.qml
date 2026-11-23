pragma Singleton

import QtQuick

QtObject {
    property var panels: []

    function iconOf(name) {
        return ""
    }

    function tree(key) {
        return ({})
    }
}
