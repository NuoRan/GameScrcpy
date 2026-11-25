import QtQuick
import QtTest
import GameScrcpy.App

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

        function test_R12_hoveringATileShowsItsCardAndStopsTheDemoWhenMotionIsReduced() {
            const view = library()
            view.contentY = 0
            const name = findChild(view, "componentName")
            verify(name !== null)
            const tile = tileOf(name)
            verify(tile !== null)
            waitForItemPolished(view)
            mouseMove(tile, tile.width / 2, tile.height / 2)
            tryVerify(() => findChild(tile, "componentTip") !== null)
            const tip = findChild(tile, "componentTip")
            tryVerify(() => tip.opened)
            const face = findChild(tip, "componentCardBody")
            verify(face !== null)
            compare(face.title, "Tap")
            compare(face.kind, "Component")
            verify(face.description !== "")
            const demo = findChild(face, "componentDemo")
            verify(demo !== null)
            compare(demo.live, true)
            Theme.reducedMotion = true
            compare(demo.live, false)
            Theme.reducedMotion = false
            mouseMove(view, 1, 1)
            tryVerify(() => findChild(tile, "componentTip") === null)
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
    }
}
