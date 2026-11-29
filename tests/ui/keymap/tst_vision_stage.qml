import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1200
    height: 800

    VisionWorkbench {
        id: visionBench
    }

    TestCase {
        id: test

        name: "VisionStageGestures"
        when: windowShown

        property var stage: null

        function named(parentItem, name, match) {
            const found = []
            const walk = item => {
                for (let i = 0; i < item.children.length; ++i) {
                    const child = item.children[i]
                    if (child.objectName === name)
                        found.push(child)
                    walk(child)
                }
            }
            walk(parentItem)
            return match !== undefined ? found.find(match) : found
        }

        function initTestCase() {
            failOnWarning(/.?/)
            visionBench.pictureSize = Qt.size(400, 300)
            visionBench.templates = [{ kind: "template", name: "Cover", x: 0.4, y: 0.1, width: 0.2, height: 0.2, picture: "" }]
            visionBench.regions = [{ kind: "region", name: "Region A", x: 0.05, y: 0.05, width: 0.25, height: 0.15 },
                                   { kind: "region", name: "Region B", x: 0.3, y: 0.3, width: 0.6, height: 0.5 }]
            visionBench.points = [{ kind: "point", name: "Point A", x: 0.15, y: 0.5 },
                                  { kind: "point", name: "Point B", x: 0.85, y: 0.15 }]
            visionBench.paths = [{ kind: "path", name: "Trail", points: [{ x: 0.05, y: 0.75 }, { x: 0.25, y: 0.85 }] }]
            visionBench.colors = [{ kind: "color", name: "Sky", color: "#4099ff" }]
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/VisionStage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.stage = component.createObject(root, { bench: visionBench, width: root.width, height: root.height })
            verify(test.stage !== null)
        }

        function cleanupTestCase() {
            if (test.stage !== null)
                test.stage.destroy()
            test.stage = null
        }

        function init() {
            failOnWarning(/.?/)
            visionBench.selectCalls = []
            visionBench.areaCalls = []
            visionBench.pointMoves = []
            visionBench.pathMoves = []
            visionBench.undoStack = []
            visionBench.redoStack = []
            visionBench.canUndo = false
            visionBench.canRedo = false
            visionBench.undone = 0
            visionBench.redone = 0
            visionBench.requestCalls = []
        }

        function test_R12_theSkipButtonOnAMaterialRowDoesNotAlsoChooseTheRow() {
            visionBench.requestItems = [{ name: "Start", kind: "template", state: "pending", current: false,
                                          existing: ["Cover"] }]
            visionBench.requesting = true
            tryVerify(() => named(test.stage, "materialRow").length === 1)
            const row = named(test.stage, "materialRow")[0]
            const skip = findChild(row, "materialSkip")
            verify(skip !== null)
            tryVerify(() => skip.visible && skip.width > 0)
            mouseClick(skip)
            compare(visionBench.requestCalls.length, 1)
            compare(visionBench.requestCalls[0].call, "skip")
            visionBench.requesting = false
            visionBench.requestItems = []
        }

        function test_R12_aDragOnAPendingMaterialRowScrollsTheListAndChoosesNothing() {
            const items = []
            for (let i = 0; i < 20; ++i)
                items.push({ name: "Item " + i, kind: "template", state: "pending", current: false, existing: [] })
            visionBench.requestItems = items
            visionBench.requesting = true
            tryVerify(() => named(test.stage, "materialsList").length === 1)
            const list = named(test.stage, "materialsList")[0]
            tryVerify(() => list.count === items.length && list.itemAtIndex(1) !== null)
            tryVerify(() => list.contentHeight > list.height)
            const row = list.itemAtIndex(1)
            mousePress(row, row.width / 2, row.height / 2)
            mouseMove(row, row.width / 2, row.height / 2 - 35, 1, Qt.LeftButton)
            mouseMove(row, row.width / 2, row.height / 2 - 70, 1, Qt.LeftButton)
            mouseRelease(row, row.width / 2, row.height / 2 - 70, Qt.LeftButton)
            tryVerify(() => list.contentY > 0)
            compare(visionBench.requestCalls.length, 0)
            visionBench.requesting = false
            visionBench.requestItems = []
        }

        function test_R12_aRegionIsChosenWhenThePressIsReleasedNotWhenItStarts() {
            visionBench.select("region", "Region A")
            const box = named(test.stage, "regionBox", item => item.modelData.name === "Region B")
            verify(box !== undefined)
            mousePress(box, box.width / 2, box.height / 2)
            compare(visionBench.selectedName, "Region A")
            mouseRelease(box, box.width / 2, box.height / 2)
            compare(visionBench.selectedName, "Region B")
        }

        function test_R12_draggingARegionMovesItAndLeavesTheChoiceAlone() {
            visionBench.select("region", "Region A")
            const startX = visionBench.regions[1].x
            const box = named(test.stage, "regionBox", item => item.modelData.name === "Region B")
            verify(box !== undefined)
            mousePress(box, box.width / 2, box.height / 2)
            mouseMove(box, box.width / 2 + 40, box.height / 2 + 6, -1, Qt.LeftButton)
            mouseRelease(box, box.width / 2 + 40, box.height / 2 + 6, Qt.LeftButton)
            compare(visionBench.selectedName, "Region A")
            compare(visionBench.areaCalls.length, 1)
            compare(visionBench.areaCalls[0].name, "Region B")
            verify(visionBench.regions[1].x > startX)
        }

        function test_R12_aPointIsChosenWhenThePressIsReleasedNotWhenItStarts() {
            visionBench.select("point", "Point A")
            const pin = named(test.stage, "pointPin", item => item.modelData.name === "Point B")
            verify(pin !== undefined)
            mousePress(pin, pin.width / 2, pin.height / 2)
            compare(visionBench.selectedName, "Point A")
            mouseRelease(pin, pin.width / 2, pin.height / 2)
            compare(visionBench.selectedName, "Point B")
        }

        function test_R12_draggingAPointMovesItAndLeavesTheChoiceAlone() {
            visionBench.select("point", "Point A")
            const startX = visionBench.points[1].x
            const pin = named(test.stage, "pointPin", item => item.modelData.name === "Point B")
            verify(pin !== undefined)
            mousePress(pin, pin.width / 2, pin.height / 2)
            mouseMove(pin, pin.width / 2 + 40, pin.height / 2 + 4, -1, Qt.LeftButton)
            mouseRelease(pin, pin.width / 2 + 40, pin.height / 2 + 4, Qt.LeftButton)
            compare(visionBench.selectedName, "Point A")
            compare(visionBench.pointMoves.length, 1)
            compare(visionBench.pointMoves[0].name, "Point B")
            verify(visionBench.points[1].x > startX)
        }

        function test_R12_aPathKnotIsChosenWhenThePressIsReleasedNotWhenItStarts() {
            visionBench.select("point", "Point A")
            const knot = named(test.stage, "pathKnot", item => item.modelData.x === 0.25)
            verify(knot !== undefined)
            mousePress(knot, knot.width / 2, knot.height / 2)
            compare(visionBench.selectedName, "Point A")
            mouseRelease(knot, knot.width / 2, knot.height / 2)
            compare(visionBench.selectedName, "Trail")
        }

        function test_R12_draggingAPathKnotMovesThePathAndLeavesTheChoiceAlone() {
            visionBench.select("point", "Point A")
            const knot = named(test.stage, "pathKnot", item => item.modelData.x === 0.25)
            verify(knot !== undefined)
            mousePress(knot, knot.width / 2, knot.height / 2)
            mouseMove(knot, knot.width / 2 + 40, knot.height / 2 + 4, -1, Qt.LeftButton)
            mouseRelease(knot, knot.width / 2 + 40, knot.height / 2 + 4, Qt.LeftButton)
            compare(visionBench.selectedName, "Point A")
            compare(visionBench.pathMoves.length, 1)
            compare(visionBench.pathMoves[0].name, "Trail")
            verify(visionBench.pathMoves[0].dx > 0)
        }

        function test_R12_aResourceRowWorksFromTheKeyboard() {
            visionBench.select("region", "Region A")
            const row = named(test.stage, "resourceRow", item => item.modelData.name === "Region B")
            verify(row !== undefined)
            row.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => row.activeFocus)
            keyClick(Qt.Key_Return)
            compare(visionBench.selectedKind, "region")
            compare(visionBench.selectedName, "Region B")
        }

        function test_R12_theDeletedResourceToastBringsItBack() {
            visionBench.select("region", "Region B")
            const before = visionBench.regions.length
            const toast = findChild(test.stage, "visionUndoToast")
            verify(toast !== null)
            verify(!toast.opened)
            test.stage.removeResource("region", "Region B")
            tryVerify(() => toast.opened)
            compare(visionBench.regions.length, before - 1)
            const undoButton = findChild(toast, "action")
            verify(undoButton !== null)
            verify(undoButton.visible)
            mouseClick(undoButton)
            tryVerify(() => !toast.opened)
            compare(visionBench.regions.length, before)
            compare(visionBench.undone, 1)
        }
    }
}
