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

        function test_R12_theCropIsChosenByDraggingABoxOnThePhoneScreen() {
            test.page.openCropDialog()
            const dialog = findChild(test.page, "videoCropDialog")
            verify(dialog !== null)
            tryVerify(() => dialog.opened)
            compare(dialog.subtitle, "Pixel 8 · 1080 × 2400")
            const picture = findChild(dialog.contentItem, "cropPicture")
            const frame = findChild(dialog.contentItem, "cropFrame")
            verify(picture.visible)
            verify(Math.abs(picture.picture.width / picture.picture.height - 1080 / 2400) < 0.01)
            compare([frame.area.x, frame.area.y, frame.area.width, frame.area.height], [0, 0, 1, 1])

            const corner = findChild(dialog.contentItem, "cropHandleBottomRight")
            const start = corner.mapToItem(frame, corner.width / 2, corner.height / 2)
            mouseDrag(frame, start.x, start.y, -picture.picture.width / 2, -picture.picture.height / 2)
            compare(AppSettings.deviceValues["aid:1/video.cropX"], 0)
            compare(AppSettings.deviceValues["aid:1/video.cropY"], 0)
            fuzzyCompare(AppSettings.deviceValues["aid:1/video.cropWidth"], 540, 20)
            fuzzyCompare(AppSettings.deviceValues["aid:1/video.cropHeight"], 1200, 20)

            AppSettings.overrides = ({ "aid:1": { "video.cropX": 270, "video.cropY": 600, "video.cropWidth": 540,
                                                  "video.cropHeight": 1200 } })
            compare([frame.area.x, frame.area.y, frame.area.width, frame.area.height], [0.25, 0.25, 0.5, 0.5])

            const whole = findChild(dialog.footer, "alternative")
            verify(whole.visible)
            compare(whole.text, "Restore the whole picture")
            mouseClick(whole)
            for (const path of ["video.cropX", "video.cropY", "video.cropWidth", "video.cropHeight"])
                compare(AppSettings.deviceValues["aid:1/" + path], 0)
        }

        function test_R12_withoutAPhoneTheCropIsTypedInPixels() {
            SettingsCatalog.enterGlobal()
            test.page.openCropDialog()
            const dialog = findChild(test.page, "videoCropDialog")
            tryVerify(() => dialog.opened)
            compare(findChild(dialog.contentItem, "cropPicture").visible, false)
            compare(dialog.subtitle, "In pixels of the phone screen; 0 sends the whole screen")
            verify(findChild(dialog.contentItem, "videoCropWidth").visible)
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
