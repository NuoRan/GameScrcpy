import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 400
    height: 300

    ProfileEditor {
        id: editor

        Component.onCompleted: {
            suggestions = [{ id: "k1", x: 200, y: 150, rx: 20, ry: 20, keyText: "F", name: "", type: "tap" }]
        }
    }

    property var draftLayer: null
    property string creationError: ""

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/KeymapDraftLayer.qml"))
        if (component.status === Component.Ready)
            root.draftLayer = component.createObject(root, { editor: editor, stage: Qt.rect(50, 40, 300, 220),
                                                   width: root.width, height: root.height })
        else
            root.creationError = component.errorString()
    }

    TestCase {
        name: "KeymapDraftLayer"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.creationError, "")
            verify(root.draftLayer !== null)
            tryVerify(() => root.draftLayer.drafts.length > 0)
            editor.placed = []
        }

        function test_R12_droppingTheDraftOutsideTheStageDoesNotPlaceIt() {
            const handle = findChild(root.draftLayer, "keymapDraftHandle")
            const draft = findChild(root.draftLayer, "keymapDraft")
            const homeX = draft.x
            const homeY = draft.y
            mousePress(handle, handle.width / 2, handle.height / 2)
            mouseMove(root.draftLayer, 390, 285)
            verify(draft.dragging)
            mouseRelease(root.draftLayer, 390, 285)
            compare(editor.placed.length, 0)
            compare(draft.x, homeX)
            compare(draft.y, homeY)
        }

        function test_R12_droppingTheDraftInsideTheStagePlacesIt() {
            const handle = findChild(root.draftLayer, "keymapDraftHandle")
            mousePress(handle, handle.width / 2, handle.height / 2)
            mouseMove(root.draftLayer, 120, 100)
            mouseRelease(root.draftLayer, 120, 100)
            compare(editor.placed.length, 1)
            compare(editor.placed[0].id, "k1")
            fuzzyCompare(editor.placed[0].x, 70 / 300, 0.0001)
            fuzzyCompare(editor.placed[0].y, 60 / 220, 0.0001)
        }
    }
}
