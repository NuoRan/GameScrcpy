import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1200
    height: 800

    TestCase {
        id: test

        name: "FilesPage"
        when: windowShown

        property var page: null

        function initTestCase() {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/FilesPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.page = component.createObject(root, { x: 60, y: 40, width: 1100, height: 700,
                                                       serial: "A" })
            verify(test.page !== null)
        }

        function cleanupTestCase() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
        }

        function init() {
            failOnWarning(/.?/)
            PhoneFiles.online = true
            PhoneFiles.loading = false
            PhoneFiles.busy = false
            PhoneFiles.problem = ""
            PhoneFiles.problemDetail = ""
            PhoneFiles.crumbs = [{ name: "", path: "/sdcard" }]
            PhoneFiles.places = [{ name: "Internal storage", path: "/sdcard", icon: "folder" }]
            PhoneFiles.folder = "/sdcard"
            PhoneFiles.entries.clear()
            PhoneFiles.clearSelection()
        }

        function addRows() {
            PhoneFiles.entries.append({ name: "capture.mp4", directory: false, sizeText: "1.2 MB",
                                        modified: new Date(2026, 0, 1), selected: false })
            PhoneFiles.entries.append({ name: "Movies", directory: true, sizeText: "",
                                        modified: new Date(2026, 0, 1), selected: false })
        }

        function rows(): var {
            const list = findChild(test.page, "filesList")
            verify(list !== null)
            tryVerify(() => list.count === 2 && list.itemAtIndex(0) !== null && list.itemAtIndex(1) !== null)
            return list
        }

        function verifyFits(menu, spot): void {
            const win = test.page.Window.window
            const at = test.page.mapToItem(win.contentItem, spot.x, spot.y)
            verify(menu.width > 0 && menu.height > 0)
            verify(at.x >= menu.margins)
            verify(at.y >= menu.margins)
            verify(at.x + menu.width + menu.margins <= win.width,
                   "right edge " + (at.x + menu.width + menu.margins) + " of " + win.width)
            verify(at.y + menu.height + menu.margins <= win.height,
                   "bottom edge " + (at.y + menu.height + menu.margins) + " of " + win.height)
        }

        function test_R12_theFileRowMenuAskedToOpenWhileItClosesOpensAtTheNewSpot() {
            test.addRows()
            const list = test.rows()
            const menu = findChild(test.page, "fileMenu")
            verify(menu !== null)
            const first = list.itemAtIndex(0)
            const second = list.itemAtIndex(1)
            const firstSpot = first.mapToItem(test.page, 500, 10)
            mouseClick(first, 500, 10, Qt.RightButton)
            tryCompare(menu, "opened", true)
            test.verifyFits(menu, firstSpot)
            fuzzyCompare(menu.x, firstSpot.x, 0.5)
            fuzzyCompare(menu.y, firstSpot.y, 0.5)
            menu.close()
            verify(menu.visible)
            verify(!menu.opened)
            const secondSpot = second.mapToItem(test.page, 200, 10)
            mouseClick(second, 200, 10, Qt.RightButton)
            tryCompare(menu, "opened", true)
            test.verifyFits(menu, secondSpot)
            fuzzyCompare(menu.x, secondSpot.x, 0.5)
            fuzzyCompare(menu.y, secondSpot.y, 0.5)
            menu.close()
            tryCompare(menu, "visible", false)
        }

        function test_R12_pressingTheEmptyListOpensTheFolderMenuAtThePress() {
            const list = findChild(test.page, "filesList")
            verify(list !== null)
            const menu = findChild(test.page, "folderMenu")
            verify(menu !== null)
            const spot = list.mapToItem(test.page, 500, 120)
            mouseClick(list, 500, 120, Qt.RightButton)
            tryCompare(menu, "opened", true)
            test.verifyFits(menu, spot)
            fuzzyCompare(menu.x, spot.x, 0.5)
            fuzzyCompare(menu.y, spot.y, 0.5)
            menu.close()
            tryVerify(() => !menu.visible)
        }
    }
}
