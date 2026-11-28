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

        name: "DevicePanelSheet"
        when: windowShown

        property var sheet: null

        function reset() {
            DeviceManager.sorted.clear()
            DeviceManager.sorted.append({ deviceId: "aid:1" })
            ExtensionPanels.panels = [{ where: "device", extension: "user/deck", name: "main", title: "Deck",
                                        extensionName: "Extras", icon: "", iconPath: "" }]
        }

        function makeSheet(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/DevicePanelSheet.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(host)
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
            test.sheet = test.makeSheet()
        }

        function cleanup() {
            test.sheet.destroy()
            test.sheet = null
            ExtensionPanels.panels = []
        }

        function test_R12_thePanelClosesWhenItsDeviceDisappears() {
            test.sheet.show("user/deck", "main", "aid:1", "Pixel 8")
            tryVerify(() => test.sheet.opened)
            verify(test.sheet.deviceRow !== null)

            DeviceManager.sorted.clear()

            tryVerify(() => !test.sheet.opened)
        }

        function test_R12_aDeviceThatIsStillThereKeepsThePanelOpen() {
            test.sheet.show("user/deck", "main", "aid:1", "Pixel 8")
            tryVerify(() => test.sheet.opened)

            DeviceManager.sorted.append({ deviceId: "aid:2" })
            wait(50)

            verify(test.sheet.opened)
        }

        function test_R12_thePanelReopensForAnotherDevice() {
            DeviceManager.sorted.clear()
            DeviceManager.sorted.append({ deviceId: "aid:2" })
            test.sheet.show("user/deck", "main", "aid:2", "Pixel 9")
            tryVerify(() => test.sheet.opened)

            DeviceManager.sorted.clear()
            tryVerify(() => !test.sheet.opened)
        }
    }
}
