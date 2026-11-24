pragma Singleton

import QtQuick

QtObject {
    property int notificationSerial: 0
    property var backdropValues: ({ url: "", landscape: false, canShoot: false, shooting: false })

    component Links: QtObject {
        property string deviceId
        property var facts
        readonly property var pictureChoices: facts !== undefined ? facts.pictureChoices ?? [] : []
        readonly property var touchChoices: facts !== undefined ? facts.touchChoices ?? [] : []
        readonly property var capture: facts !== undefined ? facts.capture ?? ({}) : ({})
        readonly property string note: facts !== undefined ? facts.note ?? "" : ""
    }

    component Backdrop: QtObject {
        property string serial
        property url url: DeviceManager.backdropValues.url
        property bool landscape: DeviceManager.backdropValues.landscape
        property bool canShoot: DeviceManager.backdropValues.canShoot
        property bool shooting: DeviceManager.backdropValues.shooting
    }

    property var links: ({})
    property var backdrops: ({})

    function linkFactsOf(device) {
        if (device === "")
            return null
        let found = links[device]
        if (found === undefined) {
            found = linksComponent.createObject(DeviceManager, { deviceId: device })
            const next = Object.assign({}, links)
            next[device] = found
            links = next
        }
        return found
    }

    function backdropOf(serial) {
        if (serial === "")
            return null
        let found = backdrops[serial]
        if (found === undefined) {
            found = backdropComponent.createObject(DeviceManager, { serial: serial })
            const next = Object.assign({}, backdrops)
            next[serial] = found
            backdrops = next
        }
        return found
    }

    Component {
        id: linksComponent

        Links {}
    }

    Component {
        id: backdropComponent

        Backdrop {}
    }

    function applyDraftPreview(serial) {}
    function clearBackground(serial) {}
    function closeDraftPreview(serial) {}
    function discardDraftPreview(serial) {}
    function finishEditing(serial, save) {}
    function focusPicture(serial) {}
    function importBackground(serial, url) {}
    function openComponent(ref) { return "" }
    function restoreEditing(serial) {}
    function saveEditing(serial) {}
    function saveEditingAs(serial, name) { return false }
    function scrollPicture(serial, dx, dy) {}
    function setPictureFrozen(serial, frozen) {}
    function shootBackground(serial) {}
    function zoomPicture(serial, zoom, x, y) {}
    property var mirrors: []
}
