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

        function offer(needsPermissions: bool): var {
            return ({ version: "1.1.0", fromVersion: "1.0.0", needsPermissions: needsPermissions,
                      newPermissions: [], notes: "" })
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
            ExtensionHost.inspectResult = ({})
            ExtensionHost.installs = []
            ExtensionUpdates.states = ({})
            ExtensionUpdates.updatingAll = false
            ExtensionUpdates.queued = 0
            ExtensionUpdates.updateAllCalls = 0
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

        function test_R12_updateAllAsksTheHostToQueueEveryOfferedUpdate() {
            ExtensionUpdates.states = ({ "demo.tools": test.offer(false) })
            test.page.tab = 2
            const all = findChild(test.page, "updateAll")
            verify(all !== null)
            compare(all.visible, true)
            compare(all.enabled, true)
            compare(all.text, "Update all")
            all.clicked()
            compare(ExtensionUpdates.updateAllCalls, 1)
        }

        function test_R12_updateAllShowsHowManyUpdatesAreLeft() {
            ExtensionUpdates.states = ({ "demo.tools": test.offer(false) })
            test.page.tab = 2
            const all = findChild(test.page, "updateAll")
            const row = findChild(test.page, "extensionUpdate")
            verify(all !== null)
            verify(row !== null)
            ExtensionUpdates.updatingAll = true
            ExtensionUpdates.queued = 2
            compare(all.text, "Updating… 2 left")
            compare(all.enabled, false)
            compare(all.busy, true)
            compare(row.enabled, false)
            ExtensionUpdates.updatingAll = false
            compare(all.text, "Update all")
            compare(row.enabled, true)
        }

        function test_R12_updateAllIsNotOfferedWithoutUpdates() {
            compare(test.page.updateCount, 0)
            const all = findChild(test.page, "updateAll")
            verify(all !== null)
            compare(all.visible, false)
        }

        function test_R12_anUpdateThatAsksForNothingNewInstallsWithoutTheDialog() {
            ExtensionUpdates.states = ({ "demo.tools": test.offer(false) })
            ExtensionHost.inspectResult = ({ ok: true, id: "demo.tools", installedVersion: "1.0.0",
                                             changes: ({ needsConsent: false }) })
            compare(test.page.installQuietUpdate("file:///tmp/demo.gsext"), true)
            compare(ExtensionHost.installs.length, 1)
            compare(ExtensionHost.installs[0], "file:///tmp/demo.gsext")
        }

        function test_R12_anUpdateThatAsksForANewPermissionWaitsForTheQuestion() {
            ExtensionUpdates.states = ({ "demo.tools": test.offer(true) })
            ExtensionHost.inspectResult = ({ ok: true, id: "demo.tools", installedVersion: "1.0.0",
                                             changes: ({ needsConsent: false }) })
            compare(test.page.installQuietUpdate("file:///tmp/demo.gsext"), false)
            compare(ExtensionHost.installs.length, 0)
        }

        function test_R12_anUpdateThatAddsADependencyWaitsForTheQuestion() {
            ExtensionUpdates.states = ({ "demo.tools": test.offer(false) })
            ExtensionHost.inspectResult = ({ ok: true, id: "demo.tools", installedVersion: "1.0.0",
                                             changes: ({ needsConsent: true }) })
            compare(test.page.installQuietUpdate("file:///tmp/demo.gsext"), false)
            compare(ExtensionHost.installs.length, 0)
        }

        function test_R12_anUpdateWithoutAChangeListWaitsForTheQuestion() {
            ExtensionUpdates.states = ({ "demo.tools": test.offer(false) })
            ExtensionHost.inspectResult = ({ ok: true, id: "demo.tools", installedVersion: "1.0.0" })
            compare(test.page.installQuietUpdate("file:///tmp/demo.gsext"), false)
            compare(ExtensionHost.installs.length, 0)
        }

        function test_R12_aPackageThatCannotBeInstalledOpensTheDialog() {
            ExtensionUpdates.states = ({ "demo.tools": test.offer(false) })
            ExtensionHost.inspectResult = ({ ok: false, id: "", problems: [{ code: "badPackage" }] })
            compare(test.page.installQuietUpdate("file:///tmp/demo.gsext"), false)
            compare(ExtensionHost.installs.length, 0)
        }
    }
}
