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
            AppCatalog.current = ""
            AppCatalog.currentApp = ({})
            AppCatalog.apps = []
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

        function appEntry(index) {
            return { packageName: "demo.app" + index, label: "App " + index, iconUrl: "", appEnabled: true, checked: false }
        }

        function test_R12_theAppGridIsOneTabStopAndArrowKeysMoveBetweenTiles() {
            AppCatalog.ready = true
            AppCatalog.problem = ""
            AppCatalog.selecting = false
            AppCatalog.current = ""
            AppCatalog.currentApp = ({ enabled: true })
            AppCatalog.apps = [appEntry(0), appEntry(1), appEntry(2), appEntry(3), appEntry(4), appEntry(5)]
            AppCatalog.calls = []

            const grid = findChild(test.page, "appGrid")
            verify(grid !== null)
            verify(grid.activeFocusOnTab)
            grid.forceActiveFocus()
            tryVerify(() => grid.activeFocus)
            tryVerify(() => grid.currentItem !== null)
            verify(grid.currentIndex >= 0)
            const columns = Math.max(1, Math.round(grid.width / grid.cellWidth))
            const start = grid.currentIndex

            keyPress(Qt.Key_Right)
            compare(grid.currentIndex, Math.min(grid.count - 1, start + 1))
            keyPress(Qt.Key_Down)
            compare(grid.currentIndex, Math.min(grid.count - 1, start + 1 + columns))
            keyPress(Qt.Key_Left)
            compare(grid.currentIndex, Math.min(grid.count - 1, start + columns))
            keyPress(Qt.Key_Up)
            compare(grid.currentIndex, start)

            const ring = findChild(grid.currentItem, "appTileFocus")
            verify(ring !== null)
            verify(ring.visible)

            AppCatalog.calls = []
            keyPress(Qt.Key_Return)
            compare(AppCatalog.calls.length, 1)
            compare(AppCatalog.calls[0].call, "launch")
            compare(AppCatalog.calls[0].package, AppCatalog.apps[start].packageName)

            keyPress(Qt.Key_Space)
            compare(AppCatalog.calls.length, 2)
            compare(AppCatalog.calls[1].call, "launch")
            compare(AppCatalog.calls[1].package, AppCatalog.apps[start].packageName)

            AppCatalog.calls = []
            AppCatalog.selecting = true
            keyPress(Qt.Key_Return)
            compare(AppCatalog.calls.length, 1)
            compare(AppCatalog.calls[0].call, "toggleChecked")
            compare(AppCatalog.calls[0].package, AppCatalog.apps[start].packageName)
            AppCatalog.selecting = false
            AppCatalog.apps = []
        }
    }
}
