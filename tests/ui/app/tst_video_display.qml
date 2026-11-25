import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 900

    TestCase {
        id: test

        name: "VideoDisplay"
        when: windowShown

        property var page: null

        function entry(title: string): var {
            return { title: title, description: "", page: "video", kind: "integer", minimum: 0, maximum: 65535,
                     perDevice: true, defaultValue: 0 }
        }

        function init() {
            failOnWarning(/.?/)
            AppSettings.toursQuiet = true
            AppSettings.values = ({})
            AppSettings.overrides = ({})
            AppSettings.deviceValues = ({})
            SettingsCatalog.searching = false
            SettingsCatalog.query = ""
            SettingsCatalog.hits = ({})
            SettingsCatalog.entries = ({
                "video.displayId": test.entry("Display"),
                "video.cropX": test.entry("Crop left edge"),
                "video.cropY": test.entry("Crop top edge"),
                "video.cropWidth": test.entry("Cropped width"),
                "video.cropHeight": test.entry("Cropped height")
            })
            SettingsCatalog.perDevicePages = ["video"]
            SettingsCatalog.pageOverrides = ({})
            SettingsCatalog.invalidOverrides = ({})
            SettingsCatalog.scopeDevice = "aid:1"
            SettingsCatalog.scopeDeviceName = "Pixel 8"
            DeviceManager.videoProblems = ({})
            DeviceManager.phones = [{
                serial: "aid:1",
                displays: [{ id: 0, width: 1080, height: 2400, rotation: 0 },
                           { id: 2, width: 1080, height: 1920, rotation: 1 }]
            }]
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/SettingsPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.page = component.createObject(root, { width: root.width, height: root.height })
            verify(test.page !== null)
        }

        function cleanup() {
            test.page.destroy()
            test.page = null
            SettingsCatalog.enterGlobal()
            SettingsCatalog.scopeDevice = ""
            SettingsCatalog.scopeDeviceName = ""
            SettingsCatalog.entries = ({})
            SettingsCatalog.perDevicePages = []
            DeviceManager.phones = []
            DeviceManager.videoProblems = ({})
            AppSettings.overrides = ({})
            AppSettings.toursQuiet = false
        }

        function test_R12_theDisplaysOfThePhoneAreListedAndOneIsChosenForThisPhone() {
            const select = findChild(test.page, "videoDisplaySelect")
            verify(select !== null)
            compare(select.model, ["Main display", "Display 2 · 1920 × 1080"])
            compare(select.currentIndex, 0)

            select.activated(1)

            compare(AppSettings.deviceValues["aid:1/video.displayId"], 2)
        }

        function test_R12_aChosenDisplayThatIsGoneStaysListedAndSaysSo() {
            AppSettings.overrides = ({ "aid:1": { "video.displayId": 5 } })

            const select = findChild(test.page, "videoDisplaySelect")
            verify(select !== null)
            compare(select.model, ["Main display", "Display 2 · 1920 × 1080", "Display 5 (not on this phone now)"])
            compare(select.currentIndex, 2)
        }

        function test_R12_aCropThatDoesNotFitTheChosenDisplaySaysItsSize() {
            const problem = findChild(test.page, "cropProblem")
            verify(problem !== null)
            compare(problem.visible, false)

            AppSettings.overrides = ({ "aid:1": { "video.cropWidth": 1080, "video.cropHeight": 1200,
                                                  "video.cropY": 1200 } })
            compare(problem.text, "")
            compare(problem.visible, false)

            AppSettings.overrides = ({ "aid:1": { "video.cropWidth": 1080, "video.cropHeight": 1300,
                                                  "video.cropY": 1200 } })
            compare(problem.text, "The crop is larger than the 1080 × 2400 display.")
            tryCompare(problem, "visible", true)

            AppSettings.overrides = ({ "aid:1": { "video.displayId": 2, "video.cropWidth": 1920,
                                                  "video.cropHeight": 1080 } })
            compare(problem.text, "")

            AppSettings.overrides = ({ "aid:1": { "video.displayId": 2, "video.cropWidth": 1080,
                                                  "video.cropHeight": 1920 } })
            compare(problem.text, "The crop is larger than the 1920 × 1080 display.")
        }

        function test_R12_whatThePhoneRefusedAboutTheVideoIsShownAboveTheVideoSettings() {
            const refusal = findChild(test.page, "videoRefusal")
            verify(refusal !== null)
            compare(refusal.visible, false)

            DeviceManager.videoProblems = ({ "aid:1": "That display is no longer on this phone" })
            DeviceManager.dataChanged()

            tryCompare(refusal, "visible", true)
            compare(refusal.title, "That display is no longer on this phone")
        }
    }
}
