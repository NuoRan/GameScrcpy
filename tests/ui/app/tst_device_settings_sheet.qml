import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 800

    Item {
        id: host

        anchors.fill: parent
    }

    TestCase {
        id: test

        name: "DeviceSettingsSheet"
        when: windowShown

        property var sheet: null
        property var touchMethod: null

        function reset() {
            AppSettings.values = ({})
            AppSettings.overrides = ({})
            AppSettings.deviceValues = ({})
            AppSettings.globalWrites = 0
            AppSettings.deviceWrites = 0
            SettingsCatalog.searching = false
            SettingsCatalog.query = ""
            SettingsCatalog.hits = ({})
            SettingsCatalog.entries = ({
                "touch.method": { title: "Touch method", description: "",
                                  choices: ["inject", "uhid", "aoa", "none"], defaultValue: "inject",
                                  perDevice: true }
            })
            SettingsCatalog.extensionGroups = []
            DeviceManager.sorted.clear()
        }

        function makeSheet(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/DeviceSettingsSheet.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(host)
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
            test.sheet = test.makeSheet()
            test.sheet.show("aid:1", "Pixel 8", "SER")
            tryVerify(() => test.sheet.opened)
            test.touchMethod = findChild(test.sheet, "phoneTouchMethod")
            verify(test.touchMethod !== null)
        }

        function cleanup() {
            test.sheet.destroy()
            test.sheet = null
            test.touchMethod = null
        }

        function test_R12_thePhoneSheetConfirmsAoaLikeTheSettingsPage() {
            compare(test.touchMethod.confirmFirst, ["aoa"])

            test.touchMethod.confirmationWanted("aoa")

            const bar = findChild(test.sheet, "phoneAoaConfirm")
            verify(bar !== null)
            tryVerify(() => bar.visible)
            compare(AppSettings.deviceWrites, 0)
        }

        function test_R12_acceptingTheAoaNoticeWritesTheDeviceValue() {
            test.touchMethod.confirmationWanted("aoa")

            const bar = findChild(test.sheet, "phoneAoaConfirm")
            tryVerify(() => bar.visible)
            verify(waitForRendering(bar))
            const use = findChild(bar, "action")
            verify(use !== null)
            mouseClick(use)

            compare(AppSettings.deviceWrites, 1)
            compare(AppSettings.deviceValues["aid:1/touch.method"], "aoa")
            compare(AppSettings.deviceValues["aid:1/touch.extension"], "")
            tryVerify(() => !bar.visible)
        }

        function test_R12_keepingTheCurrentMethodClosesTheNoticeWithoutWriting() {
            test.touchMethod.confirmationWanted("aoa")

            const bar = findChild(test.sheet, "phoneAoaConfirm")
            tryVerify(() => bar.visible)
            verify(waitForRendering(bar))
            const keep = findChild(test.sheet, "phoneAoaCancel")
            verify(keep !== null)
            mouseClick(keep)

            compare(AppSettings.deviceWrites, 0)
            tryVerify(() => !bar.visible)
        }
    }
}
