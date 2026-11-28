import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    Loader {
        id: loader

        source: "../../../src/app/qml/McpPrompts.qml"
    }

    TestCase {
        name: "McpPrompts"
        when: windowShown

        function collectFileLines(item, found) {
            if (item.objectName === "mcpFileRow")
                found.push(item)
            for (let i = 0; i < item.children.length; ++i)
                collectFileLines(item.children[i], found)
        }

        function init() {
            failOnWarning(/.?/)
            McpServer.approval = ""
            McpServer.confirmation = ({})
        }

        function cleanup() {
            McpServer.approval = ""
            McpServer.confirmation = ({})
        }

        function test_R12_aFileLineOpensItsDiffFromTheKeyboard() {
            McpServer.confirmation = {
                id: "c1",
                kind: "apply",
                client: "Claude",
                target: "phone",
                files: [
                    { path: "src/app/a.ts", added: 3, removed: 1, diff: "+added\n-removed" },
                    { path: "docs/plain.txt", added: 0, removed: 0 }
                ]
            }
            const dialog = findChild(root, "mcpConfirm")
            verify(dialog !== null)
            tryVerify(() => dialog.opened)
            const lines = []
            collectFileLines(dialog.contentItem, lines)
            compare(lines.length, 2)
            let withDiff = null
            let withoutDiff = null
            for (let i = 0; i < lines.length; ++i) {
                if (lines[i].file.path === "src/app/a.ts")
                    withDiff = lines[i]
                else
                    withoutDiff = lines[i]
            }
            verify(withDiff !== null)
            verify(withoutDiff !== null)
            verify(withDiff.activeFocusOnTab)
            compare(withoutDiff.activeFocusOnTab, false)
            withDiff.forceActiveFocus()
            verify(withDiff.activeFocus)
            keyClick(Qt.Key_Return)
            tryVerify(() => withDiff.open === true)
            const diffBox = findChild(withDiff, "mcpFileDiff")
            verify(diffBox !== null)
            tryVerify(() => diffBox.visible)
            keyClick(Qt.Key_Space)
            tryVerify(() => withDiff.open === false)
            tryVerify(() => !diffBox.visible)
        }
    }
}
