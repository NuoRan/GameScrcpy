import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    TestCase {
        id: test

        name: "ExtensionPage"
        when: windowShown

        property var page: null

        function reset() {
            ExtensionPanels.panels = []
            ExtensionPanels.calls = []
            ExtensionHost.entries = []
        }

        function makePage(id: string): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/extui/UiPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(root, { width: root.width, height: root.height, entryId: id })
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
        }

        function cleanup() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
        }

        function panel(): var {
            return ({ where: "page", id: "alice.tools/tools", key: "p1", logic: 1, name: "tools",
                      title: "Tools", extensionName: "Alice's tools", icon: "puzzle" })
        }

        function installed(): var {
            return ({ id: "alice.tools", name: "Alice's tools", key: "alice.tools@1.0.0", enabled: true,
                      active: true, usable: true, panels: [{ name: "tools" }] })
        }

        function turnedOff(): var {
            return ({ id: "alice.tools", name: "Alice's tools", key: "alice.tools@1.0.0", enabled: false,
                      active: false, usable: true, panels: [{ name: "tools" }] })
        }

        function test_R11_thePageKeepsItsTitleFromTheInstalledExtensionWhileThePanelIsAway() {
            test.page = test.makePage("alice.tools/tools")
            ExtensionHost.entries = [test.installed()]
            ExtensionPanels.panels = []

            compare(test.page.title, "Alice's tools")
            compare(test.page.gone, false)

            ExtensionPanels.panels = [test.panel()]
            compare(test.page.title, "Tools")
            compare(test.page.gone, false)
        }

        function test_R11_thePageSaysWhenItsExtensionIsGoneOrTurnedOff() {
            test.page = test.makePage("alice.tools/tools")
            ExtensionHost.entries = [test.installed()]
            ExtensionPanels.panels = [test.panel()]

            compare(test.page.gone, false)

            ExtensionHost.entries = [test.turnedOff()]
            ExtensionPanels.panels = []
            compare(test.page.gone, true)

            ExtensionHost.entries = []
            compare(test.page.gone, true)

            ExtensionPanels.panels = [test.panel()]
            compare(test.page.gone, false)
        }
    }
}
