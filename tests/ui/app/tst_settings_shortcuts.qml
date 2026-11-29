import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 700

    TestCase {
        id: test

        name: "SettingsShortcuts"
        when: windowShown

        property var page: null

        function reset() {
            AppSettings.toursQuiet = true
            AppSettings.values = ({})
            AppSettings.overrides = ({})
            AppSettings.deviceValues = ({})
            AppSettings.globalWrites = 0
            AppSettings.deviceWrites = 0
            SettingsCatalog.searching = false
            SettingsCatalog.query = ""
            SettingsCatalog.hits = ({})
            SettingsCatalog.groupHits = ({})
            SettingsCatalog.pageHits = ({})
            SettingsCatalog.entries = ({})
            SettingsCatalog.extensionGroups = []
            SettingsCatalog.perDevicePages = []
            SettingsCatalog.pageOverrides = ({})
            SettingsCatalog.invalidOverrides = ({})
            SettingsCatalog.enterGlobal()
            SettingsCatalog.scopeDevice = ""
            SettingsCatalog.scopeDeviceName = ""
            DeviceManager.phones = []
            DeviceManager.pictures = ({})
        }

        function makePage(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/SettingsPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(root, { width: root.width, height: root.height })
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
            test.page = test.makePage()
            test.page.open("shortcuts")
        }

        function cleanup() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
            AppSettings.toursQuiet = false
        }

        function anyWindowModel(): var {
            return findChild(test.page, "shortcutAnyWindow").shortcutModel
        }

        function mirrorModel(): var {
            return findChild(test.page, "shortcutMirror").shortcutModel
        }

        function test_R12_theToolbarPutsTheSearchOnTheLeftAndRestoreAllOnTheRight() {
            const tools = findChild(test.page, "shortcutTools")
            const field = findChild(test.page, "shortcutSearch")
            const chip = findChild(test.page, "assignedOnlyChip")
            const restore = findChild(test.page, "restoreAllShortcuts")
            verify(tools !== null)
            verify(field !== null)
            verify(chip !== null)
            verify(restore !== null)

            waitForItemPolished(tools)
            compare(tools.visible, true)
            compare(tools.height, Theme.size.buttonSmall)
            compare(field.width, Theme.size.searchMin)
            compare(field.implicitHeight, Theme.size.fieldSmall)
            compare(field.x, 0)
            verify(chip.x >= field.x + field.width)
            verify(restore.x >= chip.x + chip.width)
            verify(Math.abs((field.y + field.height / 2) - (chip.y + chip.height / 2)) <= 1)
            compare(restore.text, "Restore all defaults")
        }

        function test_R12_whatIsTypedInTheSearchReachesBothCards() {
            const field = findChild(test.page, "shortcutSearch")
            verify(field !== null)
            compare(anyWindowModel().query, "")
            compare(mirrorModel().query, "")

            field.text = "restore"

            compare(test.page.shortcutQuery, "restore")
            compare(anyWindowModel().query, "restore")
            compare(mirrorModel().query, "restore")

            field.text = ""

            compare(test.page.shortcutQuery, "")
            compare(anyWindowModel().query, "")
            compare(mirrorModel().query, "")
        }

        function test_R12_theAssignedOnlyChipReachesBothCardsAndReleasesThemAgain() {
            const chip = findChild(test.page, "assignedOnlyChip")
            verify(chip !== null)
            compare(chip.selected, false)
            compare(anyWindowModel().assignedOnly, false)
            compare(mirrorModel().assignedOnly, false)

            chip.clicked()

            compare(test.page.shortcutAssignedOnly, true)
            compare(chip.selected, true)
            compare(anyWindowModel().assignedOnly, true)
            compare(mirrorModel().assignedOnly, true)

            chip.clicked()

            compare(test.page.shortcutAssignedOnly, false)
            compare(chip.selected, false)
            compare(anyWindowModel().assignedOnly, false)
            compare(mirrorModel().assignedOnly, false)
        }

        function test_R12_aShortcutFilterThatMatchesNothingSaysSo() {
            const empty = findChild(test.page, "shortcutEmpty")
            verify(empty !== null)
            compare(empty.visible, false)

            const field = findChild(test.page, "shortcutSearch")
            field.text = "zzz"
            tryVerify(() => empty.visible)
            compare(empty.text, "No shortcut matches “zzz”.")

            field.text = ""
            findChild(test.page, "assignedOnlyChip").clicked()
            tryVerify(() => empty.visible)
            compare(empty.text, "No shortcut is assigned.")
            findChild(test.page, "assignedOnlyChip").clicked()
            tryVerify(() => !empty.visible)

            field.text = "zzz"
            SettingsCatalog.searching = true
            tryVerify(() => !empty.visible)
            SettingsCatalog.searching = false
            tryVerify(() => empty.visible && empty.text === "No shortcut matches “zzz”.")
            field.text = ""
            tryVerify(() => !empty.visible)
        }

        function test_R12_theGlobalSearchTakesTheToolbarOverAndHandsItBack() {
            const tools = findChild(test.page, "shortcutTools")
            const field = findChild(test.page, "shortcutSearch")
            field.text = "restore"
            findChild(test.page, "assignedOnlyChip").clicked()
            compare(anyWindowModel().query, "restore")
            compare(mirrorModel().assignedOnly, true)

            SettingsCatalog.searching = true

            compare(tools.visible, false)
            compare(anyWindowModel().query, "")
            compare(anyWindowModel().assignedOnly, false)
            compare(mirrorModel().query, "")
            compare(mirrorModel().assignedOnly, false)

            SettingsCatalog.searching = false

            compare(tools.visible, true)
            compare(anyWindowModel().query, "restore")
            compare(mirrorModel().assignedOnly, true)
        }
    }
}
