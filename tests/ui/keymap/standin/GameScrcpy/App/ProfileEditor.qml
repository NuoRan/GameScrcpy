import QtQuick

QtObject {
    signal logicActionWanted(string action)
    signal visionActionWanted(string action)
    signal visionProblem(string text)
    signal deleteAsked(int uses)

    property var logic: null
    property var vision: null
    property bool visionShown: false
    property string visionBlocked: ""
    property bool visionDirty: false
    readonly property var shownLogic: logic
    property bool componentLogic: false
    property string componentLogicName: ""
    property string componentLogicRef: ""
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

    function showVision(on) {
        if (!on) {
            visionShown = false
            return true
        }
        if (visionBlocked !== "") {
            visionProblem(visionBlocked)
            return false
        }
        logicShown = false
        visionShown = true
        return true
    }

    function showLogic(on) {
        if (on)
            visionShown = false
        logicShown = on
        return true
    }

    function backToProfileLogic() {
        componentLogic = false
        return true
    }

    function unsavedChanges() {
        return ({ dirty: dirty, keys: 0, logicFiles: 0, vision: visionDirty })
    }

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
