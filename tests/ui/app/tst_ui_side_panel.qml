import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 800
    height: 600

    property var component: null
    property string creationError: ""

    Component.onCompleted: {
        root.component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/extui/UiSidePanel.qml"))
        if (root.component.status !== Component.Ready)
            root.creationError = root.component.errorString()
    }

    function makeSide() {
        ExtensionPanels.sideStates = ({})
        ExtensionPanels.calls = []
        ExtensionPanels.setSideState("S1", "p1", true, Theme.size.extensionPanel)
        return root.component.createObject(root, {
            serial: "S1",
            topInset: 0,
            panels: [{ id: "p1", key: "k1", title: "Panel", extensionName: "Test extension",
                      icon: "", logic: "test", name: "test" }]
        })
    }

    TestCase {
        name: "UiSidePanel"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.creationError, "")
        }

        function test_R12_aCancelledDragRestoresThePanelWidth() {
            const side = root.makeSide()
            tryVerify(() => side.visible)
            const grip = findChild(side, "extensionPanelGrip")
            const before = side.panelWidth
            const press = grip.mapToItem(null, 2, 30)
            mousePress(grip, 2, 30)
            mouseMove(root, press.x - 60, press.y)
            compare(side.panelWidth, side.clampWidth(before + 60))
            side.allowed = false
            tryVerify(() => !side.visible)
            compare(side.panelWidth, before)
            mouseRelease(root, press.x - 60, press.y)
            compare(ExtensionPanels.sideStates["S1"].width, Theme.size.extensionPanel)
            side.destroy()
        }

        function test_R12_aFinishedDragKeepsTheDraggedWidth() {
            const side = root.makeSide()
            tryVerify(() => side.visible)
            const grip = findChild(side, "extensionPanelGrip")
            const before = side.panelWidth
            const press = grip.mapToItem(null, 2, 30)
            mousePress(grip, 2, 30)
            mouseMove(root, press.x - 40, press.y)
            const dragged = side.clampWidth(before + 40)
            mouseRelease(root, press.x - 40, press.y)
            compare(side.panelWidth, dragged)
            compare(ExtensionPanels.sideStates["S1"].width, dragged)
            side.destroy()
        }
    }
}
