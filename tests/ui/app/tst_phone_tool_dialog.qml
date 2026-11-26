import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1200
    height: 800

    TestCase {
        name: "PhoneToolDialog"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            AppCatalog.phoneName = "Pixel 8"
            AppCatalog.serial = "A"
            AppCatalog.problem = ""
            AppCatalog.total = 0
            AppCatalog.calls = []
        }

        function test_appsOpenInADialogOverTheDeviceList() {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/PhoneToolDialog.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const dialog = component.createObject(root)
            verify(dialog !== null)
            dialog.showApps("A", "")
            tryVerify(() => dialog.opened)
            compare(dialog.title, "Apps")
            compare(dialog.subtitle, "Pixel 8")
            const back = findChild(dialog.contentItem, "appsBack")
            verify(back !== null)
            verify(!back.visible)
            const search = findChild(dialog.contentItem, "appSearch")
            verify(search !== null)
            verify(search.visible)
            compare(AppCatalog.calls.filter(call => call.call === "openFor").length, 1)
            dialog.close()
            tryVerify(() => !dialog.visible)
            tryVerify(() => findChild(dialog.contentItem, "appSearch") === null)
            dialog.destroy()
        }
    }
}
