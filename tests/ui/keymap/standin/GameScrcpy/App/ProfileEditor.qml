import QtQuick

QtObject {
    signal logicActionWanted(string action)
    signal deleteAsked(int uses)

    property var logic: null
    property bool trying: false
    property bool preview: false
    property bool logicShown: false
    property bool dirty: false
    property string profileName: ""
    property var selection: []
    property var keys: []
    property var handedOver: []
    property int revision: 0
    property int contentRevision: 0
    property int selectionRevision: 0
    property int suggestionRevision: 0
    property bool portrait: false
    property bool gamepadPassthrough: false
    property bool canUndo: false
    property bool canRedo: false
    property int conflictCount: 0

    function setPortrait(on) {
        if (portrait === on)
            return false
        portrait = on
        return true
    }

    function markers(width, height) {
        return []
    }

    function previewMarkers(width, height) {
        return []
    }

    function suggestionMarkers(width, height) {
        return []
    }
}
