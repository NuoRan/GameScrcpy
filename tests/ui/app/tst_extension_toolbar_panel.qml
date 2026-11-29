import QtQuick
import QtTest
import GameScrcpy.Theme

Item {
    id: root

    width: 800
    height: 640

    readonly property real wideWindowWidth: 800
    readonly property real narrowWindowWidth: 288
    readonly property real tallContentHeight: 1200

    property var component: null
    property string creationError: ""
    property var panel: null

    Component.onCompleted: {
        root.component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/extui/UiToolbarPanel.qml"))
        if (root.component.status !== Component.Ready)
            root.creationError = root.component.errorString()
    }

    TestCase {
        name: "UiToolbarPanel"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.creationError, "")
        }

        function cleanup() {
            if (root.panel === null)
                return
            root.panel.close()
            tryVerify(() => !root.panel.visible)
            root.panel.destroy()
            root.panel = null
        }

        function openPanel(wantedLeft, hostWidth, hostTop = 0, hostHeight = 0) {
            root.panel = root.component.createObject(root, {
                windowWidth: hostWidth,
                wantedLeft: wantedLeft,
                windowHeight: hostHeight,
                wantedTop: hostTop,
                entry: { key: "k1", logic: 1, name: "test", title: "Panel", extensionName: "Test extension" }
            })
            verify(root.panel !== null)
            if (root.panel === null)
                return null
            root.panel.contentItem.implicitHeight = root.tallContentHeight
            place()
            root.panel.open()
            return root.panel
        }

        function place() {
            if (root.panel === null)
                return
            root.panel.x = root.panel.placedLeft
            root.panel.y = root.panel.wantedTop
        }

        function test_R12_aNarrowWindowShrinksThePanelAndKeepsItInside() {
            const panel = openPanel(200, root.narrowWindowWidth)
            tryVerify(() => panel.visible)
            compare(panel.width, root.narrowWindowWidth - 2 * Theme.space.sm)
            compare(panel.x, Theme.space.sm)
            compare(panel.x + panel.width + Theme.space.sm, root.narrowWindowWidth)
        }

        function test_R12_aWideWindowKeepsTheDesignWidthAtTheWantedLeft() {
            const panel = openPanel(400, root.wideWindowWidth)
            tryVerify(() => panel.visible)
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.x, 400)
        }

        function test_R12_aWantedLeftPastTheRightEdgeIsPulledBackInside() {
            const panel = openPanel(900, root.wideWindowWidth)
            tryVerify(() => panel.visible)
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.x, root.wideWindowWidth - panel.width - Theme.space.sm)
        }

        function test_R12_thePanelFollowsTheWindowWhenItNarrows() {
            const panel = openPanel(400, root.wideWindowWidth)
            tryVerify(() => panel.visible)
            compare(panel.x, 400)
            panel.windowWidth = root.narrowWindowWidth
            place()
            compare(panel.width, root.narrowWindowWidth - 2 * Theme.space.sm)
            compare(panel.x, Theme.space.sm)
            compare(panel.x + panel.width + Theme.space.sm, root.narrowWindowWidth)
            panel.windowWidth = root.wideWindowWidth
            place()
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.x, 400)
        }

        function test_R12_aHostThatPassesNoWindowWidthKeepsTheDesignWidth() {
            const panel = openPanel(40, 0)
            tryVerify(() => panel.visible)
            compare(panel.width, Theme.size.extensionPanel)
            compare(panel.height, Theme.size.extensionPanelMax)
            compare(panel.x, 40)
        }

        function test_R12_aShortWindowLeavesThePanelOnlyTheHeightThatIsLeft() {
            const shortHeight = 240
            const panel = openPanel(400, root.wideWindowWidth, 120, shortHeight)
            tryVerify(() => panel.visible)
            tryVerify(() => panel.implicitHeight > Theme.size.extensionPanelMax)
            compare(panel.height, shortHeight - 120 - Theme.space.sm)
            compare(panel.y, 120)
            verify(panel.y + panel.height + Theme.space.sm <= shortHeight + 0.5)
            verify(panel.height < Theme.size.extensionPanelMax)
        }

        function test_R12_aTallWindowGivesThePanelTheDesignHeightBack() {
            const shortHeight = 240
            const panel = openPanel(400, root.wideWindowWidth, 120, shortHeight)
            tryVerify(() => panel.visible)
            tryVerify(() => Math.abs(panel.height - (shortHeight - 120 - Theme.space.sm)) < 0.5)
            panel.windowHeight = root.height
            place()
            tryVerify(() => Math.abs(panel.height - Theme.size.extensionPanelMax) < 0.5)
            compare(panel.y, 120)
            verify(panel.y + panel.height + Theme.space.sm <= root.height + 0.5)
        }
    }
}
