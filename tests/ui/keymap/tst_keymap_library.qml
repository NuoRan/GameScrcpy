import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App
import "../TextFit.js" as TextFit

Item {
    id: root

    width: 860
    height: 500

    ProfileEditor {
        id: editorProfile
    }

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
            const search = findChild(test.editor, "componentSearch")
            verify(search !== null)
            search.text = "My tap"
            const view = library()
            let tile = null
            tryVerify(() => {
                tile = test.tiles(view.contentItem, []).find(item => (item.modelData.ref ?? "") === "mine/tap") ?? null
                return tile !== null
            })
            waitForRendering(root)
            const at = tile.mapToItem(view, 0, 0)
            verify(at.y >= 0)
            verify(at.y + tile.height <= view.height)
            mouseClick(tile, tile.width / 2, tile.height / 2, Qt.RightButton)
            const menu = findChild(tile, "componentTileMenu")
            verify(menu !== null)
            tryVerify(() => menu.visible)
            verify(menu.y >= tile.height)
            menu.close()
            search.text = ""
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

        function workbench() {
            const center = findChild(test.editor, "workbenchCenter")
            verify(center !== null)
            return center.parent
        }

        function checkCardInset(bench, inset) {
            compare(bench.canvasInset, inset)
            compare(bench.canvasRect.x, bench.islandRect.x + inset)
            compare(bench.canvasRect.y, bench.islandRect.y + inset)
            compare(bench.canvasRect.width, bench.islandRect.width - 2 * inset)
            verify(bench.canvasRect.y + bench.canvasRect.height
                   <= bench.islandRect.y + bench.islandRect.height - inset)
            compare(test.editor.view.x, bench.canvasRect.x)
            compare(test.editor.view.y, bench.y + bench.canvasRect.y)
            compare(test.editor.view.width, bench.canvasRect.width)
            compare(test.editor.view.height, bench.canvasRect.height)
        }

        function test_R12_theCanvasSitsInsideTheIslandWithTheCardInset() {
            const bench = workbench()
            const inset = Theme.size.pictureCardInset
            test.checkCardInset(bench, inset)
            const tools = findChild(test.editor, "workbenchTools")
            verify(tools !== null)
            verify(tools.visible)
            verify(tools.y >= bench.canvasRect.y + bench.canvasRect.height)
        }

        function test_R12_theCanvasKeepsTheCardInsetWhileTrying() {
            const bench = workbench()
            const inset = Theme.size.pictureCardInset
            try {
                editorProfile.trying = true
                test.editor.editor = editorProfile
                tryCompare(test.editor, "trying", true)
                verify(!findChild(test.editor, "workbenchTools").visible)
                compare(bench.sidebarWidth, 0)
                test.checkCardInset(bench, inset)
                compare(bench.canvasRect.width, bench.islandRect.width - 2 * inset)
            } finally {
                test.editor.editor = null
                editorProfile.trying = false
            }
        }

        function test_R12_theEditingSurfaceFollowsTheCard() {
            const picture = test.editor.picture
            const card = Qt.rect(test.editor.view.x + 12, test.editor.view.y + 9,
                                 Math.max(1, test.editor.view.width - 24),
                                 Math.max(1, test.editor.view.height - 18))
            try {
                test.editor.picture = Qt.rect(test.editor.view.x, test.editor.view.y,
                                              test.editor.view.width, test.editor.view.height)
                test.editor.card = card
                compare(test.editor.zoomView.x, card.x)
                compare(test.editor.zoomView.y, card.y)
                compare(test.editor.zoomView.width, card.width)
                compare(test.editor.zoomView.height, card.height)
                const viewport = findChild(test.editor, "viewport")
                verify(viewport !== null)
                compare(viewport.x, card.x)
                compare(viewport.y, card.y)
                compare(viewport.width, card.width)
                compare(viewport.height, card.height)
                verify(viewport.clip)
                const canvas = findChild(test.editor, "canvas")
                verify(canvas !== null)
                verify(!test.editor.insideCanvas(Qt.point(0, 0)))
                const center = test.editor.visibleCenter()
                verify(test.editor.insideCanvas(center))
                const spot = canvas.mapToItem(viewport, center.x, center.y)
                verify(spot.x >= 0 && spot.x <= viewport.width)
                verify(spot.y >= 0 && spot.y <= viewport.height)
            } finally {
                test.editor.card = Qt.rect(0, 0, 0, 0)
                test.editor.picture = picture
            }
        }

        function test_R12_theEditingDimCoversTheRoundedCardAndNothingElse() {
            const picture = test.editor.picture
            const noPicture = test.editor.noPicture
            const card = Qt.rect(test.editor.view.x + 20, test.editor.view.y + 16,
                                 Math.max(1, test.editor.view.width - 40),
                                 Math.max(1, test.editor.view.height - 32))
            const dim = findChild(test.editor, "canvasDim")
            verify(dim !== null)
            try {
                test.editor.noPicture = false
                test.editor.card = card

                test.editor.picture = card
                compare(dim.x, 0)
                compare(dim.y, 0)
                compare(dim.width, card.width)
                compare(dim.height, card.height)
                compare(dim.radius, Theme.radius.pictureCard)

                test.editor.picture = Qt.rect(card.x - card.width / 2, card.y - card.height / 2,
                                              card.width * 2, card.height * 2)
                compare(dim.x, 0)
                compare(dim.y, 0)
                compare(dim.width, card.width)
                compare(dim.height, card.height)
                compare(dim.radius, Theme.radius.pictureCard)

                test.editor.picture = Qt.rect(card.x + card.width / 4, card.y + card.height / 4,
                                              card.width / 2, card.height / 2)
                compare(dim.x, card.width / 4)
                compare(dim.y, card.height / 4)
                compare(dim.width, card.width / 2)
                compare(dim.height, card.height / 2)
                compare(dim.radius, 0)

                test.editor.card = Qt.rect(0, 0, 0, 0)
                test.editor.picture = Qt.rect(test.editor.view.x + 30, test.editor.view.y + 20, 200, 300)
                compare(dim.x, 30)
                compare(dim.y, 20)
                compare(dim.width, 200)
                compare(dim.height, 300)
                compare(dim.radius, Theme.radius.pictureCard)

                test.editor.noPicture = true
                test.editor.picture = test.editor.view
                compare(dim.radius, 0)
            } finally {
                test.editor.noPicture = noPicture
                test.editor.card = Qt.rect(0, 0, 0, 0)
                test.editor.picture = picture
            }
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
