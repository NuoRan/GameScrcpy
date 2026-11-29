import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    width: 640
    height: 480

    Component {
        id: hintComponent

        ControlHint {
            x: root.width / 2
            y: root.height / 2
        }
    }

    TestCase {
        id: testCase

        readonly property var types: ["tap", "hold", "longPress", "turbo", "swipe", "pinch", "multiPress", "wasd",
                                      "rightWalk", "padStick", "dial", "actionWheel", "camera", "padCamera", "freeLook",
                                      "tempCursor", "skill", "component", "behavior"]

        name: "ControlHint"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function make(properties: var): var {
            const hint = createTemporaryObject(hintComponent, root, properties)
            verify(hint !== null)
            return hint
        }

        function keyItems(item: var): var {
            let found = []
            for (const child of item.children) {
                if (!child.visible)
                    continue
                if (child.objectName === "hintKey")
                    found.push(child)
                found = found.concat(testCase.keyItems(child))
            }
            return found
        }

        function test_everyTypeDrawsAroundItsTouchPoint() {
            for (const type of testCase.types) {
                const hint = testCase.make({ type: type, keys: [{ slot: "press", text: "F" }], rx: 40, ry: 40, cells: 8 })
                const bounds = hint.bounds
                verify(bounds.width > 0 && bounds.height > 0, type)
                verify(bounds.x <= 0 && bounds.x + bounds.width >= 0, type)
                verify(bounds.y <= 0 && bounds.y + bounds.height >= 0, type)
            }
        }

        function test_everyTypeDrawsWithoutKeysForThumbnails() {
            for (const type of testCase.types) {
                const hint = testCase.make({ type: type, rx: 40, ry: 40, shaded: false })
                verify(hint.bounds.width > 0 && hint.bounds.height > 0, type)
                compare(testCase.keyItems(hint).filter(key => key.label !== "").length, 0, type)
            }
        }

        function test_theStickLettersCarryTheirSlots() {
            const hint = testCase.make({ type: "wasd", rx: 40, ry: 40,
                                         keys: [{ slot: "up", text: "W" }, { slot: "left", text: "A" },
                                                { slot: "down", text: "S" }, { slot: "right", text: "D" },
                                                { slot: "walk", text: "Alt" }] })
            const keys = testCase.keyItems(hint)
            compare(keys.map(key => key.slot).sort(), ["down", "left", "right", "up", "walk"])
            compare(keys.find(key => key.slot === "walk").label, "Alt")
            const walk = keys.find(key => key.slot === "walk").mapToItem(hint, 0, 0)
            verify(walk.y > 40)
            verify(hint.bounds.y + hint.bounds.height > 40)
        }

        function test_thePinchCoreIsSplitBetweenZoomingInAndOut() {
            const hint = testCase.make({ type: "pinch",
                                         keys: [{ slot: "zoomIn", text: "WheelUp", glyph: "wheelUp", prefix: "" },
                                                { slot: "zoomOut", text: "WheelDown", glyph: "wheelDown", prefix: "" }] })
            const keys = testCase.keyItems(hint)
            compare(keys.length, 2)
            const zoomIn = keys.find(key => key.slot === "zoomIn")
            const zoomOut = keys.find(key => key.slot === "zoomOut")
            compare(zoomIn.label, "WheelUp")
            const top = zoomIn.mapToItem(hint, 0, 0)
            const bottom = zoomOut.mapToItem(hint, 0, 0)
            compare(top.y, hint.bounds.y)
            compare(bottom.y, top.y + zoomIn.height)
            compare(zoomIn.width, hint.bounds.width)
            compare(zoomIn.height + zoomOut.height, hint.bounds.height)
        }

        function test_aSelectedHintIsOutlinedInTheAccent() {
            const hint = testCase.make({ type: "component", keys: [{ slot: "press", text: "H" }] })
            verify(!findChild(hint, "selectedGlow").visible)
            verify(Qt.colorEqual(hint.outline, Theme.colors.keyHintEdge))
            hint.selected = true
            verify(findChild(hint, "selectedGlow").visible)
            verify(Qt.colorEqual(hint.outline, Theme.colors.accent))
        }

        function test_aConflictIsMarkedInItsGroupColor() {
            const hint = testCase.make({ type: "tap", keys: [{ slot: "press", text: "F" }],
                                         conflictTone: Theme.accentChoices.azure })
            const dot = findChild(hint, "conflict")
            verify(!dot.visible)
            hint.conflict = true
            verify(dot.visible)
            verify(Qt.colorEqual(dot.color, Theme.accentChoices.azure))
            const center = dot.mapToItem(hint, dot.width / 2, dot.height / 2)
            verify(center.x < 0 && center.y < 0)
        }

        function test_anUnboundHintShowsItsNameFaded() {
            const hint = testCase.make({ type: "tap", keys: [{ slot: "press", text: "?" }], keyless: true,
                                         name: "Jump" })
            compare(hint.leadText, "Jump")
            compare(hint.opacity, Theme.fadedOpacity)
            compare(testCase.keyItems(hint)[0].label, "?")
        }

        function test_onlyCamerasMarkTheirTurningArea() {
            for (const type of ["camera", "padCamera", "freeLook", "skill"]) {
                const hint = testCase.make({ type: type, keys: [{ slot: "press", text: "F" }], rx: 120, ry: 80 })
                compare(findChild(hint, "cameraZone").visible, type === "camera" || type === "padCamera", type)
            }
        }

        function test_theSwipeTrackGivesWayToTheEditor() {
            const hint = testCase.make({ type: "swipe", keys: [{ slot: "press", text: "Q" }],
                                         path: [Qt.point(0, 0), Qt.point(80, -30)] })
            verify(findChild(hint, "swipeTrack").visible)
            hint.trackShown = false
            verify(!findChild(hint, "swipeTrack").visible)
        }

        function named(item: var, name: string): var {
            let found = []
            for (const child of item.children) {
                if (child.objectName === name && child.visible)
                    found.push(child)
                found = found.concat(testCase.named(child, name))
            }
            return found
        }

        function test_placesAreNumberedOnlyWhereTheOrderMatters() {
            const places = [{ x: -60, y: -30, label: "1" }, { x: 60, y: -30, label: "2" }]
            const multi = testCase.make({ type: "multiPress", keys: [{ slot: "press", text: "E" }], places: places })
            const dots = testCase.named(multi, "placeDot")
            compare(dots.length, 2)
            compare(dots[0].mapToItem(multi, 0, 0).x, -60)
            verify(multi.drawing.paint.x <= -60 - Theme.hint.placeRadius)
            verify(multi.drawing.paint.x + multi.drawing.paint.width >= 60 + Theme.hint.placeRadius)
            const pinned = testCase.make({ type: "component", keys: [{ slot: "press", text: "H" }],
                                           places: [{ x: 50, y: 0, label: "" }] })
            compare(testCase.named(pinned, "placeDot").length, 1)
        }
    }
}
