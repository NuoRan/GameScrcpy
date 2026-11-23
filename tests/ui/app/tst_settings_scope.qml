import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 700

    TestCase {
        id: test

        name: "SettingsScope"
        when: windowShown

        property var page: null
        property var row: null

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
            if (test.row !== null)
                test.row.destroy()
            test.row = null
            if (test.page !== null)
                test.page.destroy()
            test.page = null
            AppSettings.toursQuiet = false
        }

        function test_R11_openingAGroupLeavesTheDeviceScopeAlone() {
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")
            compare(SettingsCatalog.scoped, true)
            compare(SettingsCatalog.device, "aid:1")

            test.page.open("audio")

            compare(test.page.current, "audio")
            compare(SettingsCatalog.scoped, true)
            compare(SettingsCatalog.device, "aid:1")
        }

        function test_R11_aPhoneEntryOpensThatPhonesGroup() {
            test.page.destroy()
            test.page = null
            SettingsCatalog.perDevicePages = ["audio"]
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")

            test.page = test.makePage()

            compare(test.page.current, "audio")
            compare(SettingsCatalog.scoped, true)
            compare(SettingsCatalog.device, "aid:1")
        }

        function test_R11_switchingGroupsIncludingExtensionsKeepsTheScope() {
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")

            test.page.open("extensions")
            compare(test.page.current, "extensions")
            compare(SettingsCatalog.scoped, true)

            test.page.open("video")
            compare(SettingsCatalog.scoped, true)
            compare(SettingsCatalog.device, "aid:1")
        }

        function test_R11_theScopeSegmentStaysOnThePhoneItSwitchedTo() {
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")
            SettingsCatalog.enterGlobal()
            compare(SettingsCatalog.scoped, false)

            const choice = findChild(test.page, "scopeChoice")
            verify(choice !== null)
            compare(choice.currentIndex, 0)

            choice.select(1)

            compare(SettingsCatalog.scoped, true)
            compare(SettingsCatalog.device, "aid:1")
            tryCompare(choice, "currentIndex", 1)
        }

        function test_R11_extensionRowsWriteTheGlobalValueAndLeaveTheScopeAlone() {
            AppSettings.values = ({ "video.maxFps": 60 })
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")

            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/SettingRow.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.row = component.createObject(root, { path: "video.maxFps", scopeDevice: "" })
            verify(test.row !== null)
            compare(test.row.device, "")
            compare(test.row.value, 60)

            compare(test.row.commit(90), true)

            compare(AppSettings.values["video.maxFps"], 90)
            compare(AppSettings.globalWrites, 1)
            compare(AppSettings.deviceWrites, 0)
            compare(SettingsCatalog.scoped, true)
            test.row.destroy()
            test.row = null
        }
    }
}
