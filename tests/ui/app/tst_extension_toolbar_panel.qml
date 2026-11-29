import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 288
    height: 640

    readonly property var tallTree: root.makeTallTree()

    function makeTallTree() {
        const lines = []
        for (let index = 0; index < 40; ++index)
            lines.push({ type: "text", text: "Panel line " + (index + 1) })
        return ({ type: "column", children: lines })
    }

    property var component: null
    property string creationError: ""
    property var panel: null

    Component.onCompleted: {
        root.component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/extui/UiToolbarPanel.qml"))
        if (root.component.status !== Component.Ready)
            root.creationError = root.component.errorString()
    }

    function openPanel(wantedLeft, windowWidth, wantedTop, windowHeight) {
        root.panel = root.component.createObject(root, {
            windowWidth: windowWidth,
            wantedLeft: wantedLeft,
            windowHeight: windowHeight,
            wantedTop: wantedTop,
            entry: { key: "k1", logic: 1, name: "test", title: "Panel", extensionName: "Test extension" }
        })
        root.place()
        root.panel.open()
        return root.panel
    }

    function place() {
        if (root.panel === null)
            return
        root.panel.x = root.panel.placedLeft
        root.panel.y = root.panel.wantedTop
    }

    TestCase {
        name: "UiToolbarPanel"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.creationError, "")
            root.width = 288
            root.height = 640
            ExtensionPanels.trees = { k1: root.tallTree }
        }

        function cleanup() {
            ExtensionPanels.trees = ({})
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

        function test_R12_aShortWindowLeavesThePanelOnlyTheHeightThatIsLeft() {
            root.width = 800
            root.height = 240
            const panel = root.openPanel(400, root.width, 120, root.height)
            tryVerify(() => panel.visible)
            tryVerify(() => panel.implicitHeight > Theme.size.extensionPanelMax)
            compare(panel.height, root.height - 120 - Theme.space.sm)
            compare(panel.y, 120)
            verify(panel.y + panel.height + Theme.space.sm <= root.height + 0.5)
            verify(panel.height < Theme.size.extensionPanelMax)
        }

        function test_R12_aTallWindowGivesThePanelTheDesignHeightBack() {
            root.width = 800
            root.height = 240
            const panel = root.openPanel(400, root.width, 120, root.height)
            tryVerify(() => panel.visible)
            tryVerify(() => Math.abs(panel.height - (root.height - 120 - Theme.space.sm)) < 0.5)
            root.height = 640
            panel.windowHeight = root.height
            root.place()
            tryVerify(() => Math.abs(panel.height - Theme.size.extensionPanelMax) < 0.5)
            compare(panel.y, 120)
            verify(panel.y + panel.height + Theme.space.sm <= root.height + 0.5)
        }
    }
}
