import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Blueprint

Item {
    id: root

    width: 900
    height: 700

    BlueprintResults {
        id: results

        x: 300
        y: 80
    }

    TypeEditor {
        id: typeEditor

        model: null
    }

    TestCase {
        name: "PopupWindowChange"
        when: windowShown

        property int originalWidth: 0
        property int originalX: 0

        function init() {
            failOnWarning(/.?/)
            originalWidth = root.Window.window.width
            originalX = root.Window.window.x
        }

        function cleanup() {
            results.close()
            typeEditor.close()
            tryVerify(() => !results.visible && !typeEditor.visible)
            root.Window.window.width = originalWidth
            root.Window.window.x = originalX
        }

        function openResults() {
            results.results = [{ severity: "error", text: "Missing value", node: "n1" }]
            results.open()
            tryVerify(() => results.opened)
        }

        function openTypeEditor() {
            typeEditor.open()
            tryVerify(() => typeEditor.opened)
        }

        function test_R12_theCompileResultsCloseWhenTheWindowChangesSize() {
            openResults()
            root.Window.window.width = originalWidth - 120
            tryVerify(() => !results.visible)
        }

        function test_R12_theCompileResultsCloseWhenTheWindowMoves() {
            openResults()
            root.Window.window.x = originalX + 30
            tryVerify(() => !results.visible)
        }

        function test_R12_theTypeEditorClosesWhenTheWindowChangesSize() {
            openTypeEditor()
            root.Window.window.width = originalWidth - 120
            tryVerify(() => !typeEditor.visible)
        }
    }
}
