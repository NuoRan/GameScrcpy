pragma Singleton

import QtQuick

QtObject {
    property int backgroundRevision: -1
    property var mirrors: []

    function applyDraftPreview(serial) {}
    function clearBackground(serial) {}
    function closeDraftPreview(serial) {}
    function discardDraftPreview(serial) {}
    function finishEditing(serial, save) {}
    function focusPicture(serial) {}
    function importBackground(serial, url) {}
    function keymapBackground(serial) { return ({}) }
    function openComponent(ref) { return "" }
    function restoreEditing(serial) {}
    function saveEditing(serial) {}
    function saveEditingAs(serial, name) { return false }
    function scrollPicture(serial, dx, dy) {}
    function setPictureFrozen(serial, frozen) {}
    function shootBackground(serial) {}
    function zoomPicture(serial, zoom, x, y) {}
}
