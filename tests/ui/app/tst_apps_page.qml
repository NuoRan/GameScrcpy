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

        function showApps(count: int): var {
            AppCatalog.ready = true
            AppCatalog.problem = ""
            AppCatalog.selecting = false
            AppCatalog.current = ""
            AppCatalog.currentApp = ({ enabled: true })
            const list = []
            for (let i = 0; i < count; ++i)
                list.push(test.appEntry(i))
            AppCatalog.apps = list
            AppCatalog.calls = []

            const grid = findChild(test.page, "appGrid")
            verify(grid !== null)
            verify(grid.activeFocusOnTab)
            grid.forceActiveFocus()
            tryVerify(() => grid.activeFocus)
            tryVerify(() => grid.currentItem !== null)
            compare(grid.currentIndex, 0)
            return grid
        }

        function test_R12_arrowKeysMoveToTheNeighbouringTileAsItIsLaidOut() {
            const grid = test.showApps(40)
            const x0 = grid.currentItem.x
            const y0 = grid.currentItem.y

            keyClick(Qt.Key_Right)
            fuzzyCompare(grid.currentItem.x, x0 + grid.cellWidth, 0.5)
            fuzzyCompare(grid.currentItem.y, y0, 0.5)
            keyClick(Qt.Key_Down)
            fuzzyCompare(grid.currentItem.x, x0 + grid.cellWidth, 0.5)
            fuzzyCompare(grid.currentItem.y, y0 + grid.cellHeight, 0.5)
            keyClick(Qt.Key_Left)
            fuzzyCompare(grid.currentItem.x, x0, 0.5)
            fuzzyCompare(grid.currentItem.y, y0 + grid.cellHeight, 0.5)
            keyClick(Qt.Key_Up)
            compare(grid.currentIndex, 0)

            const ring = findChild(grid.currentItem, "appTileFocus")
            verify(ring !== null)
            verify(ring.visible)
            AppCatalog.apps = []
        }

        function test_R12_movingDownTheAppGridKeepsTheCurrentTileInView() {
            const grid = test.showApps(120)
            verify(grid.contentHeight > grid.height)
            const rows = Math.round(grid.contentHeight / grid.cellHeight)
            verify(rows > 1)
            for (let i = 1; i < rows; ++i) {
                keyClick(Qt.Key_Down)
                tryVerify(() => {
                    const top = grid.currentItem.mapToItem(grid, 0, 0).y
                    return top >= -0.5 && top + grid.cellHeight <= grid.height + 0.5
                })
            }
            fuzzyCompare(grid.currentItem.y, grid.cellHeight * (rows - 1), 0.5)
            AppCatalog.apps = []
        }

        function test_R12_theCurrentAppTileActivatesFromTheKeyboard() {
            const grid = test.showApps(6)

            keyClick(Qt.Key_Return)
            compare(AppCatalog.calls.length, 1)
            compare(AppCatalog.calls[0].call, "launch")
            compare(AppCatalog.calls[0].package, "demo.app0")

            keyClick(Qt.Key_Space)
            compare(AppCatalog.calls.length, 2)
            compare(AppCatalog.calls[1].call, "launch")
            compare(AppCatalog.calls[1].package, "demo.app0")

            AppCatalog.calls = []
            AppCatalog.selecting = true
            keyClick(Qt.Key_Enter)
            compare(AppCatalog.calls.length, 1)
            compare(AppCatalog.calls[0].call, "toggleChecked")
            compare(AppCatalog.calls[0].package, "demo.app0")
            AppCatalog.selecting = false
            AppCatalog.apps = []
        }

        function test_R12_theGridMenuAskedToOpenWhileItClosesOpensAtTheNewSpot() {
            const grid = test.showApps(1)
            const menu = findChild(test.page, "appsPageMenu")
            verify(menu !== null)
            mouseClick(grid, 600, 300, Qt.RightButton)
            tryCompare(menu, "opened", true)
            fuzzyCompare(menu.x, 600, 0.5)
            fuzzyCompare(menu.y, 300, 0.5)
            menu.close()
            verify(menu.visible)
            verify(!menu.opened)
            mouseClick(grid, 640, 60, Qt.RightButton)
            tryCompare(menu, "opened", true)
            fuzzyCompare(menu.x, 640, 0.5)
            fuzzyCompare(menu.y, 60, 0.5)
            menu.close()
            tryCompare(menu, "visible", false)
            AppCatalog.apps = []
        }
    }
}
