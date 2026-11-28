import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 600

    Item {
        id: host

        anchors.fill: parent
    }

    TestCase {
        name: "BatchBar"
        when: windowShown

        property var bar: null

        function init() {
            failOnWarning(/.?/)
            host.visible = true
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/BatchBar.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const made = component.createObject(host)
            verify(made !== null)
            made.visible = Qt.binding(() => made.shown)
            bar = made
        }

        function cleanup() {
            DeviceManager.batch.clear()
            bar.destroy()
            bar = null
        }

        function test_R12_leavingThePageThatShowsTheBarEndsMultipleSelection() {
            DeviceManager.batch.setSelected("phone-1", true)
            verify(DeviceManager.batch.selecting)
            tryVerify(() => bar.visible)
            host.visible = false
            verify(!DeviceManager.batch.selecting)
            compare(DeviceManager.batch.selected.length, 0)
        }

        function test_R12_theBarKeepsTheSelectionWhileItStaysOnScreen() {
            DeviceManager.batch.setSelected("phone-1", true)
            DeviceManager.batch.setSelected("phone-2", true)
            tryVerify(() => bar.visible)
            compare(DeviceManager.batch.selected.length, 2)
        }
    }
}
