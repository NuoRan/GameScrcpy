import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 800
    height: 400

    TestCase {
        id: test

        name: "VideoDisplay"
        when: windowShown

        property var row: null

        function init() {
            failOnWarning(/.?/)
            AppSettings.values = ({})
            AppSettings.overrides = ({})
            AppSettings.deviceValues = ({})
            DeviceManager.phones = [{ serial: "phone", deviceId: "phone",
                                      displays: [{ id: 0, width: 1080, height: 2400, rotation: 0 },
                                                 { id: 3, width: 2400, height: 1080, rotation: 1 }] }]
            SettingsCatalog.entries = ({
                "video.displayId": { title: "Display", description: "", page: "video", kind: "number",
                                     minimum: 0, maximum: 65535, perDevice: true, defaultValue: 0 }
            })
            SettingsCatalog.scopeDevice = ""
            SettingsCatalog.enterDevice("phone", "Phone")
            test.row = test.makeRow()
        }

        function cleanup() {
            if (test.row !== null)
                test.row.destroy()
            test.row = null
            SettingsCatalog.enterGlobal()
        }

        function makeRow(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/VideoDisplaySetting.qml"))
            compare(component.status, Component.Ready, component.errorString())
            return component.createObject(root, { path: "video.displayId", width: root.width })
        }

        function selectOf(): var {
            return findChild(test.row, "videoDisplaySelect")
        }

        function test_theMainDisplayComesFirstAndEveryDisplayThePhoneListsFollows() {
            const select = test.selectOf()
            verify(select !== null)
            compare(select.count, 2)
            compare(select.textAt(0), "Main display")
            verify(select.textAt(1).indexOf("3") >= 0)
            verify(select.textAt(1).indexOf("2400") >= 0)
        }

        function test_choosingADisplayStoresItsNumber() {
            const select = test.selectOf()
            select.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            tryVerify(() => select.popup.opened)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(AppSettings.deviceValues["phone/video.displayId"], 3)
        }

        function test_aChosenDisplayThePhoneNoLongerListsShowsAsGone() {
            test.row.destroy()
            AppSettings.deviceValues = ({ "phone/video.displayId": 5 })
            test.row = test.makeRow()
            const select = test.selectOf()
            compare(select.count, 3)
            verify(select.textAt(2).indexOf("5") >= 0)
            verify(select.textAt(2).indexOf("not on this phone") >= 0)
        }
    }
}