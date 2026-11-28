import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 800

    Item {
        id: host

        anchors.fill: parent
    }

    TestCase {
        name: "RecordingsDialog"
        when: windowShown

        property var dialog: null

        function named(item: var, name: string): var {
            const found = []
            const walk = node => {
                for (const child of node.children) {
                    if (child.objectName === name)
                        found.push(child)
                    walk(child)
                }
            }
            walk(item)
            return found
        }

        function init() {
            failOnWarning(/.?/)
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/RecordingsDialog.qml"))
            compare(component.status, Component.Ready, component.errorString())
            dialog = component.createObject(host)
            verify(dialog !== null)
        }

        function cleanup() {
            mouseMove(root, root.width - 1, root.height - 1)
            dialog.close()
            tryVerify(() => !dialog.visible)
            dialog.destroy()
            dialog = null
        }

        function test_R12_rowButtonsThatAreNotShownCannotBeReached() {
            dialog.entries = [{ when: "Today", folder: "C:/recordings/a", name: "a" },
                              { when: "Yesterday", folder: "C:/recordings/b", name: "b" }]
            dialog.open()
            tryVerify(() => dialog.opened)
            mouseMove(root, root.width - 1, root.height - 1)
            const rows = named(dialog.contentItem, "recordingRow")
            compare(rows.length, 2)
            const open = named(rows[1], "recordingRowOpen")[0]
            const more = named(rows[1], "recordingRowMore")[0]
            verify(!open.enabled)
            verify(!more.enabled)
            rows[1].forceActiveFocus(Qt.TabFocusReason)
            verify(open.enabled)
            verify(more.enabled)
            open.forceActiveFocus(Qt.TabFocusReason)
            verify(more.enabled)
            rows[0].forceActiveFocus(Qt.TabFocusReason)
            verify(!more.enabled)
        }
    }
}
