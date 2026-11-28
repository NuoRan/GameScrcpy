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
        property var catalogGroups: null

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
            SettingsCatalog.pageHits = ({})
            SettingsCatalog.groupHits = ({})
            if (test.catalogGroups === null)
                test.catalogGroups = SettingsCatalog.groups
            SettingsCatalog.groups = test.catalogGroups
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

        function test_R11_aValueThatNoLongerAppliesShowsItsReasonAndCanBeRemoved() {
            SettingsCatalog.entries = ({ "video.maxFps": { title: "Frame rate", description: "", page: "video",
                                                           kind: "integer", minimum: 1, maximum: 240 } })
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")
            SettingsCatalog.invalidOverrides = ({
                "aid:1": [{ path: "video.maxFps", reason: "Not for this device" }]
            })
            test.page.open("video")

            const shown = findChild(test.page, "invalidOverrides")
            verify(shown !== null)
            compare(shown.visible, true)
            const line = findChild(shown, "invalidOverrideText")
            verify(line !== null)
            compare(line.text, "Frame rate no longer applies here: Not for this device")

            AppSettings.deviceValues = ({ "aid:1/video.maxFps": 90 })
            const remove = findChild(shown, "invalidOverrideForget")
            verify(remove !== null)
            waitForItemPolished(shown)
            mouseClick(remove, remove.width / 2, remove.height / 2)
            compare(AppSettings.deviceValues["aid:1/video.maxFps"], undefined)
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

        function itemsUnder(item: Item): list<Item> {
            let found = [item]
            for (const child of item.children)
                found = found.concat(itemsUnder(child))
            return found
        }

        function sectionsOf(name: string): list<Item> {
            return itemsUnder(test.page).filter(item => item.holdsSettings !== undefined && item.name === name)
        }

        function sidebarRows(): list<Item> {
            return itemsUnder(test.page).filter(item => item.objectName === "settingsGroup")
        }

        function test_R12_theSidebarAndTheSectionsTakeTheirNamesAndTitlesFromTheCatalog() {
            const names = ["video", "window", "audio", "input", "shortcuts", "phone", "recording", "ai", "mcp",
                           "appearance", "startup", "extensions", "about"]
            SettingsCatalog.groups = names.map(name => ({ name: name, title: "Group " + name }))
            const rows = test.sidebarRows()
            compare(rows.map(row => row.text), names.map(name => "Group " + name))
            for (const name of names) {
                const sections = test.sectionsOf(name)
                compare(sections.length, 1, "sections named " + name)
                compare(sections[0].title, "Group " + name)
                test.page.open(name)
                compare(test.page.currentText, "Group " + name)
            }
        }

        function test_R12_searchShowsOnlyTheGroupsItsHitsAreIn() {
            SettingsCatalog.searching = true
            SettingsCatalog.pageHits = ({ video: 3 })
            SettingsCatalog.groupHits = ({ window: 3 })
            compare(test.sectionsOf("window")[0].visible, true)
            compare(test.sectionsOf("video")[0].visible, false)
            compare(test.sectionsOf("recording")[0].visible, false)
            const details = {}
            for (const row of test.sidebarRows())
                details[row.text] = row.detail
            compare(details["Mirror window"], "3")
            compare(details["Mirrored picture"], "")
            compare(details["Recording and screenshots"], "")
        }

        function test_R12_theStartAtLogonRowIsASettingThatSearchAndGlobalSearchFind() {
            SettingsCatalog.entries = ({ "startup.startAtLogon": { title: "Start GameScrcpy when you sign in to Windows",
                                                                   description: "Opens in the notification area.",
                                                                   page: "general", group: "startup", perDevice: false } })
            const row = findChild(test.page, "startAtLogonRow")
            verify(row !== null)
            compare(row.title, "Start GameScrcpy when you sign in to Windows")

            test.page.showSetting("general", "startup.startAtLogon")
            compare(test.page.current, "startup")
            tryCompare(row, "visible", true)

            test.page.open("video")
            SettingsCatalog.searching = true
            SettingsCatalog.hits = ({ "startup.startAtLogon": true })
            SettingsCatalog.groupHits = ({ startup: 1 })
            compare(row.visible, true)

            SettingsCatalog.hits = ({})
            SettingsCatalog.groupHits = ({})
            compare(row.visible, false)

            SettingsCatalog.hits = ({ "startup.startAtLogon": true })
            SettingsCatalog.groupHits = ({ startup: 1 })
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")
            compare(row.visible, false)
        }
    }
}
