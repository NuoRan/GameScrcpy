pragma Singleton

import QtQuick

QtObject {
    id: backdrops

    readonly property Backdrop shared: Backdrop {}

    function forWindow(window) {
        return backdrops.shared
    }

    function attachWindow(window) {
    }
}
