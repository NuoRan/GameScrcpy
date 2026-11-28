import QtQuick
import QtTest
import GameScrcpy.Theme

Item {
    id: root

    property var panel: null

    width: 600
    height: 700

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/StartPanel.qml"))
        root.panel = component.createObject(root, { width: Theme.size.startPanel })
    }

    TestCase {
        name: "StartPanel"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            verify(root.panel !== null)
        }

        function test_theStartPanelIsTallEnoughForItsHeadingAndItsChoices() {
            const panel = root.panel
            waitForRendering(root)
            let bottom = 0
            for (const child of panel.children) {
                if (child.visible && child.anchors.fill !== panel)
                    bottom = Math.max(bottom, child.y + child.height)
            }
            verify(bottom > 0)
            fuzzyCompare(panel.implicitHeight, bottom + Theme.space.lg, 0.5)
        }
    }
}
