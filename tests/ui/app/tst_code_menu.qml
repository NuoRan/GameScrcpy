import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 600
    height: 400

    property var editor: null

    ScriptWorkbench {
        id: benchStub
    }

    ScriptDocument {
        id: doc

        bench: benchStub
        body: "alpha\ngamma\ndelta"
    }

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ScriptWorkbenchEditor.qml"))
        editor = component.createObject(root, { document: doc, width: root.width, height: root.height })
    }

    TestCase {
        id: test

        name: "CodeMenu"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function reopenWhileClosing(secondX, secondY): void {
            const code = findChild(root.editor, "code")
            const menu = findChild(root.editor, "codeMenu")
            verify(code !== null)
            verify(menu !== null)
            tryVerify(() => code.width > 0 && code.height > 0)
            compare(menu.parent, root.editor)
            const firstSpot = code.mapToItem(root.editor, 48, 26)
            mouseClick(code, 48, 26, Qt.RightButton)
            tryCompare(menu, "opened", true)
            fuzzyCompare(menu.x, firstSpot.x, 0.5)
            fuzzyCompare(menu.y, firstSpot.y, 0.5)
            menu.close()
            verify(menu.visible)
            verify(!menu.opened)
            const secondSpot = code.mapToItem(root.editor, secondX, secondY)
            mouseClick(code, secondX, secondY, Qt.RightButton)
            tryCompare(menu, "opened", true)
            fuzzyCompare(menu.x, secondSpot.x, 0.5)
            fuzzyCompare(menu.y, secondSpot.y, 0.5)
            menu.close()
            tryVerify(() => !menu.visible)
        }

        function test_R12_theCodeMenuAskedToOpenWhileItClosesOpensAtTheNewSpot() {
            reopenWhileClosing(200, 52)
        }

        function test_R12_theCodeMenuAskedToOpenAwayFromItsFadingSurfaceWhileItClosesOpensAtTheNewSpot() {
            reopenWhileClosing(20, 8)
        }
    }
}
