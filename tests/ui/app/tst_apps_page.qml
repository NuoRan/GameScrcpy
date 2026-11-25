import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1100
    height: 700

    TestCase {
        id: test

        name: "AppsPage"
        when: windowShown

        property var page: null

        function initTestCase() {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/AppsPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.page = component.createObject(root, { width: root.width, height: root.height, serial: "A" })
            verify(test.page !== null)
        }

        function cleanupTestCase() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
        }

        function init() {
            failOnWarning(/.?/)
            AppCatalog.phoneName = "Pixel 8"
            AppCatalog.serial = "A"
            AppCatalog.loading = false
            AppCatalog.ready = false
            AppCatalog.canInstall = false
            AppCatalog.needsMirror = false
            AppCatalog.problem = ""
            AppCatalog.canRetry = false
            AppCatalog.activity = ""
            AppCatalog.total = 0
            AppCatalog.games = 0
            AppCatalog.selecting = false
            AppCatalog.checkedCount = 0
            AppCatalog.busy = false
            AppCatalog.calls = []
            DeviceManager.calls = []
        }

        function test_R10_withoutMirroringThePageExplainsAndOffersToStart() {
            AppCatalog.canInstall = true
            AppCatalog.needsMirror = true
            AppCatalog.problem = "Connect without mirroring to see the app list. Installing APKs works without it."

            const alert = findChild(test.page, "appsProblem")
            verify(alert !== null)
            verify(alert.visible)
            compare(alert.title, AppCatalog.problem)
            compare(alert.actionText, "Connect without mirroring")

            const install = findChild(test.page, "installApkButton")
            verify(install !== null)
            verify(install.enabled)

            alert.actionTriggered()
            compare(DeviceManager.calls.length, 1)
            compare(DeviceManager.calls[0].call, "connectWithoutWindow")
            compare(DeviceManager.calls[0].serial, "A")
        }

        function test_R10_withoutAdbThePageAsksForAConnectionAndInstallsNothing() {
            AppCatalog.problem = "Connect this phone with USB debugging or wireless debugging to see its apps"

            const alert = findChild(test.page, "appsProblem")
            verify(alert.visible)
            compare(alert.actionText, "")

            const install = findChild(test.page, "installApkButton")
            verify(!install.enabled)

            alert.actionTriggered()
            compare(DeviceManager.calls.length, 0)
        }

        function test_R10_aMirroringPhoneKeepsTheInstallButtonAndHasNoProblem() {
            AppCatalog.canInstall = true
            AppCatalog.needsMirror = false

            const alert = findChild(test.page, "appsProblem")
            verify(!alert.visible)

            const install = findChild(test.page, "installApkButton")
            verify(install.enabled)
        }

        function test_R11_thePageOpensItsPhoneOnceAndAgainOnlyForAnother() {
            test.page.destroy()
            test.page = null
            AppCatalog.calls = []

            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/AppsPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.page = component.createObject(root, { width: root.width, height: root.height, serial: "A" })
            verify(test.page !== null)
            compare(AppCatalog.calls.filter(call => call.call === "openFor").length, 1)

            test.page.target = "display:1"
            compare(AppCatalog.calls.filter(call => call.call === "openFor").length, 2)

            test.page.serial = "B"
            const opened = AppCatalog.calls.filter(call => call.call === "openFor")
            compare(opened.length, 3)
            compare(opened[2].serial, "B")
        }
    }
}
