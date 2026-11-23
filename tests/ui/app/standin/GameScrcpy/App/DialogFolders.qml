pragma Singleton

import QtQuick

QtObject {
    property var applied: []
    property var opened: []
    property var remembered: []

    function apply(dialog, purpose) {
        applied = applied.concat([{ dialog: dialog, purpose: purpose }])
    }

    function open(dialog, purpose) {
        apply(dialog, purpose)
        opened = opened.concat([{ dialog: dialog, purpose: purpose }])
    }

    function remember(dialog, purpose) {
        remembered = remembered.concat([{ dialog: dialog, purpose: purpose }])
    }

    function clear() {
        applied = []
        opened = []
        remembered = []
    }
}
