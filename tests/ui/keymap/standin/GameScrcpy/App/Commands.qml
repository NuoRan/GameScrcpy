pragma Singleton

import QtQuick

QtObject {
    property var shortcuts: ({})

    function shortcutText(id) {
        return shortcuts[id] ?? ""
    }
}
