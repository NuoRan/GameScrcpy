import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 640
    height: 480

    QtObject {
        id: sessionStub

        property var calls: []
        property bool accepts: true

        function saveAs(name) {
            calls = calls.concat([name])
            return accepts ? { ok: true } : { ok: false, problem: "The folder is read-only" }
        }
    }

    Loader {
        id: loader

        source: "../../../src/app/qml/SaveAsDialog.qml"
    }

    TestCase {
        name: "SaveAsDialog"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            sessionStub.calls = []
            sessionStub.accepts = true
            loader.item.session = sessionStub
            loader.item.open()
            const field = findChild(loader.item.contentItem, "saveAsName")
            field.text = "Hero copy"
            field.selectAll()
            field.forceActiveFocus()
            tryVerify(() => loader.item.opened)
        }

        function cleanup() {
            loader.item.session = null
            loader.item.close()
            tryVerify(() => !loader.item.visible)
        }

        function beginWithFocus() {
            const dialog = loader.item
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "saveAsName")
            verify(field.activeFocus)
            return field
        }

        function test_R12_returnInTheNameFieldSaves() {
            const field = beginWithFocus()
            keyClick(Qt.Key_Return)
            compare(sessionStub.calls, ["Hero copy"])
            tryVerify(() => !loader.item.visible)
        }

        function test_R12_enterInTheNameFieldSaves() {
            const field = beginWithFocus()
            keyClick(Qt.Key_Enter)
            compare(sessionStub.calls, ["Hero copy"])
            tryVerify(() => !loader.item.visible)
        }

        function test_R12_returnWithAnEmptyNameSavesNothing() {
            const field = beginWithFocus()
            field.text = ""
            verify(loader.item.acceptEnabled === false)
            keyClick(Qt.Key_Return)
            compare(sessionStub.calls, [])
            verify(loader.item.visible)
        }
    }
}
