import QtQuick
import QtTest
import GameScrcpy.Theme

Item {
    id: root

    width: 288
    height: 640

    property var component: null
    property string creationError: ""
    property var panel: null

    Component.onCompleted: {
        root.component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/extui/UiToolbarPanel.qml"))
        if (root.component.status !== Component.Ready)
            root.creationError = root.component.errorString()
    }

    function openPanel(wantedLeft, windowWidth) {
        root.panel = root.component.createObject(root, {
            windowWidth: windowWidth,
            wantedLeft: wantedLeft,
            entry: { key: "k1", logic: 1, name: "test", title: "Panel", extensionName: "Test extension" }
        })
        root.place()
        root.panel.open()
        return root.panel
    }

    function place() {
        if (root.panel !== null)
            root.panel.x = root.panel.placedLeft
    }

    TestCase {
        name: "UiToolbarPanel"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.creationError, "")
            root.width = 288
        }

        function cleanup() {
            if (root.panel === null)
                return
            root.panel.close()
            tryVerify(() => !root.panel.visible)
            root.panel.destroy()
            root.panel = null
        }

        function test_R12_aNarrowWindowShrinksThePanelAndKeepsItInside() {
            const panel = root.openPanel(200, root.width)
            tryVerify(() => panel.visible)
            compare(panel.width, root.width - 2 * Theme.space.sm)
            compare(panel.x, Theme.space.sm)
            compare(panel.x + panel.width + Theme.space.sm, root.width)
        }

        function test_R12_aWideWindowKeepsTheDesignWidthAtTheWantedLeft() {
            root.width = 800
            const panel = root.openPanel(400, root.width)
            tryVerify(() => panel.visible)
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.x, 400)
        }

        function test_R12_aWantedLeftPastTheRightEdgeIsPulledBackInside() {
            root.width = 800
            const panel = root.openPanel(900, root.width)
            tryVerify(() => panel.visible)
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.x, root.width - panel.width - Theme.space.sm)
        }

        function test_R12_thePanelFollowsTheWindowWhenItNarrows() {
            root.width = 800
            const panel = root.openPanel(400, root.width)
            tryVerify(() => panel.visible)
            compare(panel.x, 400)
            root.width = 288
            panel.windowWidth = root.width
            root.place()
            compare(panel.width, root.width - 2 * Theme.space.sm)
            compare(panel.x, Theme.space.sm)
            compare(panel.x + panel.width + Theme.space.sm, root.width)
            root.width = 800
            panel.windowWidth = root.width
            root.place()
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.x, 400)
        }

        function test_R12_aHostThatPassesNoWindowWidthKeepsTheDesignWidth() {
            const panel = root.openPanel(40, 0)
            tryVerify(() => panel.visible)
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.x, 40)
        }
    }
}
