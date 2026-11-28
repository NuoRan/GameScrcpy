import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 700

    TestCase {
        id: test

        name: "SettingsCategories"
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
        }

        function cleanup() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
            AppSettings.toursQuiet = false
        }

        function categoryIndices(): var {
            const indices = []
            for (let i = 0; i < test.page.navGroups.length; ++i)
                if (test.page.navGroups[i].label === undefined)
                    indices.push(i)
            return indices
        }

        function test_R12_arrowKeysMoveBetweenCategories() {
            const indices = test.categoryIndices()
            verify(indices.length >= 2)
            test.page.stepCategory(1, indices[0])
            tryCompare(test.page, "current", test.page.navGroups[indices[1]].name)
            tryVerify(() => { const f = test.page.Window.window.activeFocusItem; return f !== null && f.objectName === "settingsGroup" })

            keyClick(Qt.Key_Up)
            tryCompare(test.page, "current", test.page.navGroups[indices[0]].name)
            tryVerify(() => { const f = test.page.Window.window.activeFocusItem; return f !== null && f.objectName === "settingsGroup" })

            keyClick(Qt.Key_Down)
            tryCompare(test.page, "current", test.page.navGroups[indices[1]].name)
        }

        function test_R12_arrowsClampAtTheEnds() {
            const indices = test.categoryIndices()
            const last = indices[indices.length - 1]
            const lastName = test.page.navGroups[last].name
            test.page.stepCategory(1, indices[indices.length - 2])
            tryCompare(test.page, "current", lastName)
            tryVerify(() => { const f = test.page.Window.window.activeFocusItem; return f !== null && f.objectName === "settingsGroup" })

            keyClick(Qt.Key_Down)
            compare(test.page.current, lastName)

            const first = indices[0]
            const firstName = test.page.navGroups[first].name
            test.page.stepCategory(-1, indices[1])
            tryCompare(test.page, "current", firstName)
            tryVerify(() => { const f = test.page.Window.window.activeFocusItem; return f !== null && f.objectName === "settingsGroup" })

            keyClick(Qt.Key_Up)
            compare(test.page.current, firstName)
        }

        function test_R12_searchingRowsDoNotStealArrows() {
            const indices = test.categoryIndices()
            test.page.stepCategory(1, indices[0])
            tryCompare(test.page, "current", test.page.navGroups[indices[1]].name)
            SettingsCatalog.query = "audio"
            SettingsCatalog.searching = true

            keyClick(Qt.Key_Down)
            compare(test.page.current, test.page.navGroups[indices[1]].name)
            compare(SettingsCatalog.query, "audio")

            SettingsCatalog.searching = false
            SettingsCatalog.query = ""
        }
    }
}
