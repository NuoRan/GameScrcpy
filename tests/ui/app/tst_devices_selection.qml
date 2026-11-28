import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 1100
    height: 700

    TestCase {
        name: "DevicesPageSelection"
        when: windowShown

        property var page: null

        function init() {
            failOnWarning(/.?/)
            AppSettings.toursQuiet = true
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/DevicesPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            page = component.createObject(root, { width: root.width, height: root.height })
            verify(page !== null)
        }

        function cleanup() {
            DeviceManager.batch.clear()
            page.destroy()
            page = null
        }

        function test_R12_leavingTheDevicesPageEndsMultipleSelection() {
            DeviceManager.batch.setSelected("phone-1", true)
            DeviceManager.batch.selecting = true
            page.visible = false
            verify(!DeviceManager.batch.selecting)
            compare(DeviceManager.batch.selected.length, 0)
        }
    }
}
