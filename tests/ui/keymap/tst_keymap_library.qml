import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App
import "../TextFit.js" as TextFit

Item {
    id: root

    width: 860
    height: 500

    TestCase {
        id: test

        name: "KeymapLibrary"
        when: windowShown

        property var editor: null

        function initTestCase() {
            failOnWarning(/.?/)
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/KeymapEditor.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.editor = component.createObject(root, {
                width: root.width,
                height: root.height,
                serial: "demo",
                picture: Qt.rect(0, 0, 288, 640),
                barTop: 0
            })
            verify(test.editor !== null)
        }

        function cleanupTestCase() {
            if (test.editor !== null)
                test.editor.destroy()
            test.editor = null
        }

        function library() {
            return findChild(test.editor, "library")
        }

        function tileOf(item) {
            let node = item
            while (node !== null && node.objectName !== "componentTile")
                node = node.parent
            return node
        }

        function test_R10_theLastComponentIsReachableAtTheBottom() {
            const view = library()
            verify(view !== null)
            verify(view.contentHeight > view.height)
            view.contentY = view.contentHeight - view.height
            const fresh = findChild(view, "newComponent")
            verify(fresh !== null)
            const tile = tileOf(fresh)
            verify(tile !== null)
            const at = tile.mapToItem(view, 0, 0)
            verify(at.y >= 0)
            verify(at.y + tile.height <= view.height)
        }

        function test_R10_theLibraryHasAScrollBar() {
            const view = library()
            verify(view !== null)
            verify(findChild(view, "libraryScrollBar") !== null)
        }

        function test_R10_theWheelOverATileScrollsTheLibrary() {
            const view = library()
            view.contentY = 0
            const tile = findChild(view, "componentTile")
            verify(tile !== null)
            const at = tile.mapToItem(view, tile.width / 2, tile.height / 2)
            mouseWheel(view, at.x, at.y, 0, -120)
            tryVerify(() => view.contentY > 0)
        }

        function tiles(item, found) {
            if (item.objectName === "componentTile")
                found.push(item)
            for (let i = 0; i < item.children.length; ++i)
                test.tiles(item.children[i], found)
            return found
        }

        function test_R12_theComponentMenuOpensBelowItsBlock() {
            ComponentLibrary.mine = [{ ref: "mine/tap", name: "My tap", description: "Taps once",
                                       icon: "pointer", extensionId: "" }]
            const view = library()
            let tile = null
            tryVerify(() => {
                tile = test.tiles(view.contentItem, []).find(item => (item.modelData.ref ?? "") === "mine/tap") ?? null
                return tile !== null
            })
            const at = tile.mapToItem(view, 0, 0)
            if (at.y < 0 || at.y + tile.height > view.height)
                view.contentY += at.y - view.height / 2
            mouseClick(tile, tile.width / 2, tile.height / 2, Qt.RightButton)
            const menu = findChild(test.editor, "componentTileMenu")
            verify(menu !== null)
            tryVerify(() => menu.visible)
            verify(menu.y >= tile.height)
            menu.close()
            ComponentLibrary.mine = []
        }

        function test_R11_theBackdropComesFromThePhoneAndFollowsWhatThePhoneReports() {
            test.editor.noPicture = true
            tryVerify(() => test.editor.backdropFacts !== null)
            compare(test.editor.backdropUrl, "")
            compare(test.editor.backdropCanShoot, false)

            DeviceManager.backdropValues = ({ url: "file:///pictures/a.png", landscape: false, canShoot: true,
                                              shooting: false })
            tryCompare(test.editor, "backdropUrl", "file:///pictures/a.png")
            compare(test.editor.backdropCanShoot, true)
            compare(test.editor.backdropShooting, false)

            DeviceManager.backdropValues = ({ url: "file:///pictures/a.png", landscape: false, canShoot: true,
                                              shooting: true })
            tryCompare(test.editor, "backdropShooting", true)
            compare(test.editor.backdropUrl, "file:///pictures/a.png")

            DeviceManager.backdropValues = ({ url: "file:///pictures/b.png", landscape: true, canShoot: false,
                                              shooting: false })
            tryCompare(test.editor, "backdropUrl", "file:///pictures/b.png")
            compare(test.editor.backdropCanShoot, false)
        }

        function test_theCentreIslandLeavesThePictureUncovered() {
            const center = findChild(test.editor, "workbenchCenter")
            verify(center !== null)
            const face = findChild(center, "face")
            verify(face !== null)
            verify(!face.visible)
        }

        function test_R12_theEditorKeepsItsTextInsideAtTheSmallestWindow() {
            test.editor.width = Theme.size.windowMinWidth
            test.editor.height = Theme.size.windowMinHeight
            try {
                for (const language of ["zh_CN", "en"]) {
                    verify(TestLanguage.use(language))
                    waitForRendering(test.editor)
                    compare(TextFit.overflows(test.editor), [], language)
                }
            } finally {
                TestLanguage.use("en")
                test.editor.width = root.width
                test.editor.height = root.height
            }
        }
    }
}
