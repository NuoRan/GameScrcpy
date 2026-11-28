import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 800

    TestCase {
        id: test

        name: "ExtensionsPage"
        when: windowShown

        property var page: null

        function entry(): var {
            return ({ id: "demo.tools", name: "Demo tools", key: "demo.tools@1.0.0", version: "1.0.0",
                      enabled: true, active: true, usable: true, points: ["panel"], problems: [],
                      builtin: false, description: "A demo extension", authors: [] })
        }

        function makePage(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ExtensionsPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(root, { width: root.width, height: root.height })
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            ExtensionHost.entries = [test.entry()]
            ExtensionUpdates.states = ({})
            ExtensionPanels.panels = []
            FileAccess.folders = ({})
            HardwareAccess.grants = ({})
            AppSettings.toursQuiet = true
            test.page = test.makePage()
        }

        function cleanup() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
            ExtensionHost.entries = []
            AppSettings.toursQuiet = false
        }

        function test_R12_anExtensionCardOpensItsMenuFromTheKeyboard() {
            const card = findChild(test.page, "extensionCard")
            verify(card !== null)
            compare(card.activeFocusOnTab, true)
            const menu = findChild(card, "extensionCardMenu")
            verify(menu !== null)
            card.forceActiveFocus()
            verify(card.activeFocus)
            keyClick(Qt.Key_Return)
            tryVerify(() => menu.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !menu.opened)
            card.forceActiveFocus()
            keyClick(Qt.Key_Menu)
            tryVerify(() => menu.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !menu.opened)
            card.forceActiveFocus()
            keyClick(Qt.Key_F10, Qt.ShiftModifier)
            tryVerify(() => menu.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !menu.opened)
            card.forceActiveFocus()
            keyClick(Qt.Key_Space)
            tryVerify(() => menu.opened)
        }
    }
}
