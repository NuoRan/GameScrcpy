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
    property var tryingCalls: []
    property bool logicShown: false
    property bool logicFolderReady: false
    property bool logicOpenFails: false
    property int logicFolderOpenCalls: 0
    property int logicExternalOpenCalls: 0
    property bool dirty: false
    property string profileName: ""
    property var selection: []
    property var keys: []
    property var handedOver: []
    property var bound: []
    property int gestures: 0

    function inputOfKey(scanCode, modifiers) {
        return "Key" + scanCode
    }

    function inputOfMouse(button, modifiers) {
        return "Mouse" + button
    }

    function inputOfWheel(x, y, modifiers) {
        return "Wheel"
    }

    function bindInput(target, slot, name) {
        bound = bound.concat([{ target: target, slot: slot, name: name }])
    }

    function rebind(target, slot, name) {
        bound = bound.concat([{ target: target, replacing: slot, name: name }])
    }

    function endGesture() {
        gestures += 1
    }
    property int revision: 0
    property int contentRevision: 0
    property int selectionRevision: 0
    property int suggestionRevision: 0
    property bool portrait: false
    property bool gamepadPassthrough: false
    property bool canUndo: false
    property bool canRedo: false
    property int conflictCount: 0

    function setTrying(on) {
        tryingCalls = tryingCalls.concat([on])
        if (on) {
            logicShown = false
            visionShown = false
        }
        trying = on
    }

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

    function openLogicFolder() {
        logicFolderOpenCalls += 1
        return logicFolderReady && !logicOpenFails
    }

    function openLogicExternally() {
        logicExternalOpenCalls += 1
        return logicFolderReady && !logicOpenFails
    }

    property var keyLogicFileRows: []

    function keyLogicFiles() {
        return keyLogicFileRows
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

    property var selectCalls: []
    property var renameCalls: []
    property var renameCodeCalls: []
    property var cells: []

    function select(ids) {
        selection = ids.slice()
        selectionRevision += 1
        selectCalls.push(ids.slice())
    }

    function componentOf(id) {
        return ""
    }

    function wheelCells(id) {
        return cells
    }

    function wheelTargets(id) {
        return []
    }

    function behaviorParams(id) {
        return []
    }

    function behaviorParamsUnreadable(id) {
        return false
    }

    function attachmentsOf(id) {
        return []
    }

    function attachable(id) {
        return []
    }

    function codeNameProblem(id, wanted) {
        return ""
    }

    function renameCode(id, wanted) {
        renameCodeCalls.push(wanted)
        return true
    }

    function rename(id, name) {
        renameCalls.push(name)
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
