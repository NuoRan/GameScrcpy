import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Blueprint

Item {
    id: root

    width: 1280
    height: 980

    property var selectionKeys: []
    property var storedView: ({ x: 0, y: 0, zoom: 1 })

    BlueprintMock {
        id: mock
    }

    BlueprintCanvas {
        id: canvas

        anchors.fill: parent
        selection: root.selectionKeys
        viewState: root.storedView
        check: mock.check
        catalog: mock.catalog
        describeEntry: id => mock.entryHint(id)
        describeNode: key => mock.nodeHint(key)
        onSelectionEdited: keys => root.selectionKeys = keys
        onViewEdited: (x, y, zoom) => root.storedView = { x: x, y: y, zoom: zoom }
        onInsertRequested: (wire, node) => mock.insertOnWire(wire, node)
    }

    SignalSpy {
        id: inserts

        target: canvas
        signalName: "insertRequested"
    }

    SignalSpy {
        id: connects

        target: canvas
        signalName: "connectRequested"
    }

    SignalSpy {
        id: rewires

        target: canvas
        signalName: "rewireRequested"
    }

    SignalSpy {
        id: disconnects

        target: canvas
        signalName: "disconnectRequested"
    }

    SignalSpy {
        id: additions

        target: canvas
        signalName: "addChosen"
    }

    SignalSpy {
        id: removals

        target: canvas
        signalName: "removeRequested"
    }

    SignalSpy {
        id: profileFinds

        target: canvas
        signalName: "profileFindRequested"
    }

    SignalSpy {
        id: favorites

        target: canvas
        signalName: "favoriteToggled"
    }

    SignalSpy {
        id: alignments

        target: canvas
        signalName: "alignRequested"
    }

    SignalSpy {
        id: watches

        target: canvas
        signalName: "watchToggled"
    }

    SignalSpy {
        id: moves

        target: canvas
        signalName: "moved"
    }

    SignalSpy {
        id: values

        target: canvas
        signalName: "valueEdited"
    }

    SignalSpy {
        id: selections

        target: canvas
        signalName: "selectionEdited"
    }

    SignalSpy {
        id: views

        target: canvas
        signalName: "viewEdited"
    }

    SignalSpy {
        id: sizes

        target: canvas
        signalName: "measured"
    }

    TestCase {
        name: "BlueprintCanvas"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            canvas.graph = { key: "reset", kind: "events", nodes: [], wires: [], comments: [] }
            canvas.graph = mock.eventGraph()
            root.selectionKeys = []
            canvas.snap = false
            canvas.pendingFocus = ""
            canvas.favorites = []
            root.storedView = { x: 0, y: 0, zoom: 1 }
            mock.calls = []
            for (const spy of [connects, rewires, disconnects, additions, removals, moves, values, selections,
                               views, sizes, inserts, profileFinds, favorites, alignments, watches])
                spy.clear()
            canvas.forceActiveFocus()
            wait(0)
        }

        function cleanup() {
            mouseMove(canvas, 1, 1)
            const popups = [canvas.picker, findChild(canvas, "bpWireMenu"), findChild(canvas, "bpPinMenu"),
                            findChild(canvas, "bpNodeMenu")]
            for (const popup of popups) {
                if (popup !== null && popup.visible) {
                    popup.close()
                    tryVerify(() => !popup.visible)
                }
            }
            canvas.definitionOf = null
        }

        function pinItem(node, pin, output) {
            const block = findChild(canvas, "bpNode_" + node)
            verify(block !== null, "node " + node)
            const name = "bpPin_" + node + "_" + pin
            const stack = [block]
            while (stack.length > 0) {
                const item = stack.pop()
                if (item.objectName === name && item.output === output && item.visible)
                    return item
                for (const child of item.children)
                    stack.push(child)
            }
            fail("no pin " + name)
            return null
        }

        function centerOf(item) {
            return item.mapToItem(canvas, item.width / 2, item.height / 2)
        }

        function pinCenter(node, pin, output) {
            const block = findChild(canvas, "bpNode_" + node)
            verify(block !== null, "node " + node)
            const side = output ? "out" : "in"
            return block.mapToItem(canvas, block.pinX(side), block.anchorY(side, pin))
        }

        function argsOf(spy, index) {
            return Array.prototype.slice.call(spy.signalArguments[index])
        }

        function chipOf(node, pin) {
            return findChild(pinItem(node, pin, false).parent, "pinChip")
        }

        function press(point, modifiers) {
            mousePress(canvas, point.x, point.y, Qt.LeftButton, modifiers ?? Qt.NoModifier)
        }

        function glide(from, to) {
            for (let step = 1; step <= 6; ++step)
                mouseMove(canvas, from.x + (to.x - from.x) * step / 6, from.y + (to.y - from.y) * step / 6, -1,
                          Qt.LeftButton)
        }

        function dragBetween(from, to, modifiers) {
            press(from, modifiers)
            glide(from, to)
            mouseRelease(canvas, to.x, to.y, Qt.LeftButton, modifiers ?? Qt.NoModifier)
        }

        function test_nodesWiresAndCommentsFollowTheGraph() {
            for (const key of ["fTap", "find", "reroute", "log", "flash"])
                verify(findChild(canvas, "bpNode_" + key) !== null, key)
            for (const key of ["w1", "w6", "w14", "w15"])
                verify(findChild(canvas, "bpWire_" + key) !== null, key)
            for (const key of ["c1", "c2", "c3"])
                verify(findChild(canvas, "bpComment_" + key) !== null, key)
            const fTap = findChild(canvas, "bpNode_fTap")
            compare(fTap.x, 40)
            compare(fTap.y, 60)
            verify(fTap.width >= Theme.size.bpNodeWidth)
            compare(fTap.Accessible.name, "Event: 按键 F · 单击")
            const pin = pinItem("find", "pos", true)
            compare(pin.Accessible.name, "Output: 位置")
            tryVerify(() => sizes.count > 0)
            const reported = sizes.signalArguments[sizes.count - 1][0]
            verify(Object.keys(reported).length > 0)
        }

        function test_aBlockMarksWhatTheDraftAddsOrChanges() {
            const graph = mock.eventGraph()
            for (const node of graph.nodes) {
                if (node.key === "pick")
                    node.diff = "added"
                else if (node.key === "wait")
                    node.diff = "changed"
            }
            canvas.graph = graph
            wait(0)
            const added = findChild(canvas, "bpDiff_pick")
            verify(added !== null)
            verify(added.visible)
            const changed = findChild(canvas, "bpDiff_wait")
            verify(changed !== null)
            verify(changed.visible)
            const plain = findChild(canvas, "bpDiff_fTap")
            verify(plain === null || plain.visible === false)

            canvas.graph = mock.eventGraph()
            wait(0)
            const cleared = findChild(canvas, "bpDiff_pick")
            verify(cleared === null || cleared.visible === false)
        }

        function test_dragFromAnOutputToAnInputConnects() {
            dragBetween(centerOf(pinItem("pressKey", "exec", true)), centerOf(pinItem("log", "exec", false)))
            compare(connects.count, 1)
            compare(argsOf(connects, 0), ["pressKey", "exec", "log", "exec"])
        }

        function test_dragFromAnInputPutsTheOutputFirst() {
            dragBetween(centerOf(pinItem("fireUp", "exec", false)), centerOf(pinItem("moveOff", "exec", true)))
            compare(connects.count, 1)
            compare(argsOf(connects, 0), ["moveOff", "exec", "fireUp", "exec"])
        }

        function test_r11_aPinIsHitWithinSixteenScreenPixelsAtEveryZoom() {
            for (const zoom of [1, 0.9, 0.75, 0.5, 0.25]) {
                root.storedView = { x: 0, y: 0, zoom: zoom }
                wait(0)
                const from = pinCenter("pressKey", "exec", true)
                dragBetween(Qt.point(from.x + Theme.size.bpPinHit / 2 - 1, from.y),
                            centerOf(pinItem("log", "exec", false)))
                compare(connects.count, 1, "zoom " + zoom)
                compare(argsOf(connects, 0), ["pressKey", "exec", "log", "exec"])
                compare(moves.count, 0, "zoom " + zoom)
                connects.clear()
                moves.clear()
            }
        }

        function test_r11_aPressBeyondSixteenScreenPixelsFromAPinDragsTheBlock() {
            for (const zoom of [1, 0.9, 0.75, 0.5, 0.25]) {
                root.storedView = { x: 0, y: 0, zoom: zoom }
                wait(0)
                const from = pinCenter("find", "pos", true)
                const beyond = Qt.point(from.x - Theme.size.bpPinHit / 2 - 3, from.y)
                dragBetween(beyond, Qt.point(beyond.x, beyond.y + 80))
                compare(connects.count, 0, "zoom " + zoom)
                compare(moves.count, 1, "zoom " + zoom)
                connects.clear()
                moves.clear()
            }
        }

        function test_r11_theCompactOutputOfAPureBlockIsHitWithinSixteenScreenPixels() {
            for (const zoom of [1, 0.9, 0.5]) {
                root.storedView = { x: 0, y: 0, zoom: zoom }
                wait(0)
                const dot = pinItem("aiming", "value", true)
                const centre = centerOf(dot)
                const beyond = Qt.point(centre.x - Theme.size.bpPinHit / 2 - 3, centre.y)
                dragBetween(beyond, Qt.point(beyond.x, beyond.y + 80))
                compare(moves.count, 1, "zoom " + zoom)
                dragBetween(centre, Qt.point(centre.x, centre.y + 80))
                compare(moves.count, 1, "zoom " + zoom)
                moves.clear()
            }
        }

        function test_r11_aWireFollowsItsBlockOnTheSameFrame() {
            const line = findChild(canvas, "bpWire_w1")
            verify(line !== null)
            verify(line.visible)
            const from = findChild(canvas, "bpNode_fTap")
            verify(from !== null)
            const before = line.start.x
            from.modelX = from.modelX + 40
            fuzzyCompare(line.start.x - before, 40, 0.5)
        }

        function test_r11_aWireThatAppearsWithANewBlockIsVisibleAtOnce() {
            canvas.graph = {
                key: "fresh",
                kind: "events",
                nodes: [
                    mock.block("one", "action", "action", "terminal", "一", 40, 60, [mock.exec("exec", "")],
                               [mock.exec("exec", "")]),
                    mock.block("two", "action", "action", "terminal", "二", 300, 60, [mock.exec("exec", "")],
                               [mock.exec("exec", "")])
                ],
                wires: [mock.line("wFresh", "one", "exec", "two", "exec", "exec")],
                comments: []
            }
            const line = findChild(canvas, "bpWire_wFresh")
            verify(line !== null)
            compare(line.visible, true)
            const one = findChild(canvas, "bpNode_one")
            const two = findChild(canvas, "bpNode_two")
            verify(one !== null)
            verify(two !== null)
            fuzzyCompare(line.start.x, one.x + one.outX, 0.5)
            fuzzyCompare(line.end.x, two.x + two.inX, 0.5)
        }

        function test_dragFromAConnectedOutputToAnotherInputAsksForASecondWire() {
            dragBetween(centerOf(pinItem("pick", "exec", true)), centerOf(pinItem("flash", "exec", false)))
            compare(connects.count, 1)
            compare(argsOf(connects, 0), ["pick", "exec", "flash", "exec"])
            compare(rewires.count, 0)
            verify(findChild(canvas, "bpWire_w2") !== null)
        }

        function test_severalWiresFromOneOutputAreAllDrawn() {
            mock.connectPins("pick", "exec", "flash", "exec")
            canvas.graph = mock.graph
            wait(0)
            const wires = (canvas.graph.wires ?? []).filter(wire => wire.from === "pick" && wire.fromPin === "exec")
            compare(wires.length, 2)
            for (const wire of wires)
                verify(findChild(canvas, "bpWire_" + wire.key) !== null, wire.key)
            compare(mock.pinOf("pick", "exec", true).connected, true)
            compare(findChild(canvas, "bpNode_pick").opacity, 1)
        }

        function test_hoveringAPinShowsItsNameItsTypeAndWhatTheMemberDoes() {
            canvas.describePin = (node, pin) => ({ type: "Position", description: "Where it was found" })
            const pin = pinItem("find", "pos", true)
            verify(findChild(pin, "bpPinTip_find_pos") === null)
            mouseMove(pin, pin.width / 2, pin.height / 2)
            tryVerify(() => findChild(pin, "bpPinTip_find_pos") !== null)
            const tip = findChild(pin, "bpPinTip_find_pos")
            tryVerify(() => tip.visible)
            tryVerify(() => findChild(tip, "bpPinCardFace") !== null)
            const face = findChild(tip, "bpPinCardFace")
            compare(face.title, "位置")
            compare(face.kind, "Position")
            compare(face.description, "Where it was found")
            canvas.describePin = null
            mouseMove(canvas, 5, 5)
            tryVerify(() => findChild(pin, "bpPinTip_find_pos") === null)
        }

        function test_R12_aPinCardSaysWhatHappensWhenItIsLeftEmpty() {
            canvas.describePin = (node, pin) => ({ type: "Duration", description: "", required: true,
                                                  fallback: "0 s" })
            const pin = pinItem("find", "pos", true)
            mouseMove(pin, pin.width / 2, pin.height / 2)
            tryVerify(() => findChild(pin, "bpPinTip_find_pos") !== null)
            const face = findChild(findChild(pin, "bpPinTip_find_pos"), "bpPinCardFace")
            verify(face !== null)
            compare(face.facts.length, 2)
            compare(face.facts[0].label, "Required")
            compare(face.facts[0].value, "Yes")
            compare(face.facts[1].value, "0 s")
            canvas.describePin = null
            mouseMove(canvas, 5, 5)
            tryVerify(() => findChild(pin, "bpPinTip_find_pos") === null)
        }

        function test_R12_hoveringANodeTitleShowsTheSameCardAsThePicker() {
            const title = findChild(canvas, "bpNodeTitle_wait")
            verify(title !== null)
            mouseMove(title, title.width / 2, title.height / 2)
            tryVerify(() => findChild(canvas, "bpNodeCard_wait") !== null)
            const card = findChild(canvas, "bpNodeCard_wait")
            tryVerify(() => card.opened)
            const face = findChild(card, "bpNodeCardFace")
            verify(face !== null)
            compare(face.title, "等待")
            compare(face.kind, "Action")
            verify(face.inputs.length >= 1)
            mouseMove(canvas, 5, 5)
            tryVerify(() => findChild(canvas, "bpNodeCard_wait") === null)
        }

        function test_hoveringAnIncompatiblePinShowsTheReason() {
            const from = centerOf(pinItem("fTap", "exec", true))
            const to = centerOf(pinItem("branch", "cond", false))
            press(from)
            glide(from, to)
            const reason = findChild(canvas, "bpReason")
            tryVerify(() => reason.visible)
            compare(findChild(canvas, "bpReasonText").text, mock.check("fTap", "exec", "branch", "cond"))
            mouseRelease(canvas, to.x, to.y)
            compare(connects.count, 0)
            verify(!reason.visible)
        }

        function test_dropOnEmptyCanvasOpensTheFilteredPicker() {
            const from = centerOf(pinItem("pressKey", "exec", true))
            const empty = Qt.point(1120, 600)
            dragBetween(from, empty)
            compare(connects.count, 0)
            const picker = canvas.picker
            tryVerify(() => picker.opened)
            compare(picker.fromNode, "pressKey")
            compare(picker.fromPin, "exec")
            verify(findChild(picker.contentItem, "bpPickerHeader").visible)
            compare(mock.calls[mock.calls.length - 1].fromNode, "pressKey")
            const search = findChild(picker.contentItem, "bpPickerSearch")
            tryVerify(() => search.activeFocus)
            for (const letter of "wait")
                keyClick(letter)
            tryVerify(() => mock.calls[mock.calls.length - 1].query === "wait")
            compare(picker.items.length, 1)
            const row = findChild(findChild(picker.contentItem, "bpPickerList"), "bpPickerItem_wait")
            verify(row !== null)
            compare(row.height, Theme.size.menuItem)
            const tip = findChild(picker.contentItem, "bpPickerTip")
            verify(tip !== null)
            verify(!tip.visible)
            waitForItemPolished(findChild(picker.contentItem, "bpPickerList"))
            waitForItemPolished(picker.contentItem.parent)
            mouseMove(row, row.width / 2, row.height / 2)
            tryVerify(() => tip.visible)
            compare(tip.text, "等待")
            compare(tip.detail, "等一段时间再往下走。")
            const card = findChild(picker, "bpPickerCard")
            verify(card !== null)
            tryVerify(() => card.opened)
            const face = findChild(card, "bpEntryCard")
            verify(face !== null)
            compare(face.title, "等待")
            compare(face.description, "等一段时间再往下走。")
            verify(face.inputs.length >= 1)
            keyClick(Qt.Key_Return)
            compare(additions.count, 1)
            const added = additions.signalArguments[0]
            compare(added[0], "wait")
            fuzzyCompare(added[1], empty.x, 1)
            fuzzyCompare(added[2], empty.y, 1)
            compare(added[3], "pressKey")
            compare(added[4], "exec")
            tryVerify(() => !picker.opened)
        }

        function test_componentBlocksFoldIntoRowsWithASecondLevel() {
            const picker = canvas.picker
            picker.show(10, 10, 100, 100, "", "", "")
            tryVerify(() => picker.opened)
            const list = findChild(picker.contentItem, "bpPickerList")
            tryVerify(() => findChild(list, "bpPickerFolder_fire") !== null)
            verify(findChild(list, "bpPickerFolder_aim") !== null)
            compare(findChild(list, "bpPickerItem_fire.press"), null)
            const fire = findChild(list, "bpPickerFolder_fire")
            compare(fire.title, "开火 · F")
            compare(findChild(list, "bpPickerFolder_aim").title, "开镜")
            mouseClick(fire)
            tryVerify(() => findChild(list, "bpPickerItem_fire.release") !== null)
            verify(findChild(list, "bpPickerBack") !== null)
            compare(findChild(list, "bpPickerFolder_fire"), null)
            keyClick(Qt.Key_Left)
            tryVerify(() => findChild(list, "bpPickerFolder_fire") !== null)
            const search = findChild(picker.contentItem, "bpPickerSearch")
            for (const letter of "kaihuo")
                keyClick(letter)
            tryVerify(() => findChild(list, "bpPickerItem_fire.press") !== null)
            compare(findChild(list, "bpPickerFolder_fire"), null)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !picker.opened)
        }

        function test_R12_thePickerCardFollowsTheKeyboardRow() {
            const picker = canvas.picker
            picker.show(10, 10, 100, 100, "", "", "")
            tryVerify(() => picker.opened)
            const search = findChild(picker.contentItem, "bpPickerSearch")
            tryVerify(() => search.activeFocus)
            search.text = "fire"
            tryVerify(() => picker.items.length === 2)
            waitForItemPolished(findChild(picker.contentItem, "bpPickerList"))
            const card = findChild(picker, "bpPickerCard")
            tryVerify(() => card.opened)
            const face = findChild(card, "bpEntryCard")
            compare(face.title, "开火 · 按下")
            keyClick(Qt.Key_Down)
            tryVerify(() => findChild(card, "bpEntryCard").title === "开火 · 松开")
            keyClick(Qt.Key_Escape)
            tryVerify(() => !picker.opened)
            tryVerify(() => !card.opened)
        }

        function test_R12_thePickerFindsBlocksByTheirDescription() {
            const picker = canvas.picker
            picker.catalog = (node, pin, query) => {
                const needle = query.trim().toLowerCase()
                return [
                    { id: "find", title: "Find", description: "Looks for a picture on the screen.", group: "",
                      tone: "vision", icon: "search", inputs: [], outputs: [] },
                    { id: "wait", title: "Wait", description: "Waits a while.", group: "", tone: "wait",
                      icon: "timer", inputs: [], outputs: [] }
                ].filter(item => needle === "" || item.title.toLowerCase().indexOf(needle) >= 0
                        || item.description.toLowerCase().indexOf(needle) >= 0)
            }
            picker.show(10, 10, 100, 100, "", "", "")
            tryVerify(() => picker.opened)
            const search = findChild(picker.contentItem, "bpPickerSearch")
            tryVerify(() => search.activeFocus)
            search.text = "picture"
            tryVerify(() => picker.items.length === 1)
            compare(picker.items[0].id, "find")
            search.text = "  "
            tryVerify(() => picker.items.length === 2)
            picker.close()
        }

        function test_thePickerTakesTheFirstResultWithReturn() {
            const picker = canvas.picker
            picker.show(10, 10, 100, 100, "", "", "")
            tryVerify(() => picker.opened)
            const search = findChild(picker.contentItem, "bpPickerSearch")
            tryVerify(() => search.activeFocus)
            search.text = "fire"
            compare(picker.items.length, 2)
            compare(picker.current, 1)
            keyClick(Qt.Key_Return)
            compare(additions.count, 1)
            compare(additions.signalArguments[0][0], "fire.press")
        }

        function test_thePickerMovesDownBeforeReturn() {
            const picker = canvas.picker
            picker.show(10, 10, 100, 100, "", "", "")
            tryVerify(() => picker.opened)
            const search = findChild(picker.contentItem, "bpPickerSearch")
            tryVerify(() => search.activeFocus)
            search.text = "fire"
            compare(picker.current, 1)
            keyClick(Qt.Key_Down)
            compare(picker.current, 2)
            keyClick(Qt.Key_Up)
            compare(picker.current, 1)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(additions.count, 1)
            compare(additions.signalArguments[0][0], "fire.release")
        }

        function test_R10_thePickerSaysWhereABlockComesFromAndIfItIsOld() {
            const picker = canvas.picker
            const before = picker.catalog
            picker.catalog = (node, pin, query) => [
                { id: "call.library:library.ts:addTwo", title: "Add Two", description: "Adds two numbers.",
                  group: "", tone: "function", icon: "puzzle" },
                { id: "call.macro:blueprints/macros.gsbp:combo", title: "Combo", description: "",
                  group: "", tone: "function", icon: "puzzle" },
                { id: "wait", title: "Wait", description: "Old wait.", group: "", tone: "wait", icon: "timer",
                  deprecated: true, deprecatedNote: "Use Delay instead." }
            ]
            picker.show(10, 10, 100, 100, "", "", "")
            tryVerify(() => picker.opened)
            const list = findChild(picker.contentItem, "bpPickerList")
            tryVerify(() => findChild(list, "bpPickerItem_call.library:library.ts:addTwo") !== null)
            const code = findChild(list, "bpPickerItem_call.library:library.ts:addTwo")
            compare(code.Accessible.role, Accessible.ListItem)
            compare(code.Accessible.name, "Add Two · Code · From library.ts")
            compare(code.Accessible.description, "Adds two numbers.")
            const macro = findChild(list, "bpPickerItem_call.macro:blueprints/macros.gsbp:combo")
            verify(macro !== null)
            compare(macro.Accessible.name, "Combo · Library · From blueprints/macros.gsbp")
            const old = findChild(list, "bpPickerItem_wait")
            verify(old !== null)
            compare(old.Accessible.name, "Wait · Deprecated")
            compare(old.Accessible.description, "Old wait.\nUse Delay instead.")
            picker.close()
            picker.catalog = before
        }

        function test_altClickDisconnects() {
            const at = pinCenter("branch", "cond", false)
            mouseClick(canvas, at.x, at.y, Qt.LeftButton, Qt.AltModifier)
            compare(disconnects.count, 1)
            compare(argsOf(disconnects, 0), ["branch", "cond"])
            compare(connects.count, 0)
        }

        function test_controlDragMovesTheWires() {
            dragBetween(centerOf(pinItem("fireUp", "exec", true)), centerOf(pinItem("moveOff", "exec", true)),
                        Qt.ControlModifier)
            compare(rewires.count, 1)
            compare(argsOf(rewires, 0), ["fireUp", "exec", "moveOff", "exec"])
            compare(connects.count, 0)
        }

        function test_marqueeSelectsAndDeleteRemoves() {
            dragBetween(Qt.point(30, 150), Qt.point(480, 280))
            const keys = canvas.selection.slice().sort()
            compare(keys, ["bag", "fHold"])
            verify(selections.count > 0)
            keyClick(Qt.Key_Delete)
            compare(removals.count, 1)
            compare(removals.signalArguments[0][0].slice().sort(), ["bag", "fHold"])
        }

        function test_clickSelectsAndModifiersToggle() {
            const fTap = findChild(canvas, "bpNode_fTap")
            mouseClick(fTap, fTap.width / 2, Theme.size.bpHeader / 2)
            compare(canvas.selection, ["fTap"])
            const pick = findChild(canvas, "bpNode_pick")
            mouseClick(pick, pick.width / 2, Theme.size.bpHeader / 2, Qt.LeftButton, Qt.ControlModifier)
            compare(canvas.selection, ["fTap", "pick"])
            mouseClick(fTap, fTap.width / 2, Theme.size.bpHeader / 2, Qt.LeftButton, Qt.ShiftModifier)
            compare(canvas.selection, ["pick"])
            keyClick(Qt.Key_A, Qt.ControlModifier)
            verify(canvas.selection.length > 20)
            keyClick(Qt.Key_Escape)
            compare(canvas.selection, [])
        }

        function test_R11_anOutsideSelectionMovesTheHighlightAfterTheCanvasSelected() {
            const fTap = findChild(canvas, "bpNode_fTap")
            mouseClick(fTap, fTap.width / 2, Theme.size.bpHeader / 2)
            compare(canvas.selection, ["fTap"])
            verify(fTap.selected)
            root.selectionKeys = ["pick"]
            wait(0)
            compare(canvas.selection, ["pick"])
            verify(!fTap.selected)
            verify(findChild(canvas, "bpNode_pick").selected)
        }

        function test_R11_aPanSendsOneViewEditWhenTheDragEnds() {
            const before = views.count
            mousePress(canvas, 1120, 600, Qt.MiddleButton)
            for (let step = 1; step <= 6; ++step)
                mouseMove(canvas, 1120 + step * 10, 600, -1, Qt.MiddleButton)
            compare(views.count, before)
            compare(canvas.viewState.x, 0)
            mouseRelease(canvas, 1180, 600, Qt.MiddleButton)
            compare(views.count, before + 1)
            compare(argsOf(views, before), [-60, 0, 1])
        }

        function test_R11_aViewFromOutsideMovesTheCanvasAfterAPan() {
            const before = views.count
            mousePress(canvas, 1120, 600, Qt.MiddleButton)
            for (let step = 1; step <= 4; ++step)
                mouseMove(canvas, 1120 + step * 10, 600 + step * 5, -1, Qt.MiddleButton)
            mouseRelease(canvas, 1160, 620, Qt.MiddleButton)
            compare(views.count, before + 1)
            compare(canvas.viewState.x, -40)
            compare(canvas.viewState.y, -20)
            views.clear()
            root.storedView = { x: 100, y: 50, zoom: 1.5 }
            wait(0)
            compare(views.count, 0)
            compare(canvas.zoom, 1.5)
            const at = findChild(canvas, "bpNode_fTap").mapToItem(canvas, 0, 0)
            fuzzyCompare(at.x, -90, 1)
            fuzzyCompare(at.y, 15, 1)
        }

        function test_R11_aFocusRequestSelectsAndCentresTheNode() {
            const fTap = findChild(canvas, "bpNode_fTap")
            mouseClick(fTap, fTap.width / 2, Theme.size.bpHeader / 2)
            compare(canvas.selection, ["fTap"])
            const before = views.count
            root.selectionKeys = ["find"]
            canvas.revealNode("find")
            tryVerify(() => views.count > before && !canvas.animating)
            compare(canvas.selection, ["find"])
            verify(findChild(canvas, "bpNode_find").selected)
            verify(!fTap.selected)
            const find = findChild(canvas, "bpNode_find")
            fuzzyCompare(canvas.viewState.x + canvas.width / 2, find.x + find.width / 2, 1)
            fuzzyCompare(canvas.viewState.y + canvas.height / 2, find.y + find.height / 2, 1)
        }

        function test_draggingANodeEmitsMovedWithSnap() {
            canvas.snap = true
            const fTap = findChild(canvas, "bpNode_fTap")
            const from = fTap.mapToItem(canvas, fTap.width / 2, Theme.size.bpHeader / 2)
            dragBetween(from, Qt.point(from.x + 37, from.y + 21))
            compare(moves.count, 1)
            compare(moves.signalArguments[0][0], ["fTap"])
            compare(moves.signalArguments[0][1], 40)
            compare(moves.signalArguments[0][2], 20)
        }

        function test_draggingACommentMovesTheNodesInside() {
            const box = findChild(canvas, "bpComment_c3")
            const from = box.mapToItem(canvas, Theme.space.x5l, Theme.size.bpCommentTitle / 2)
            dragBetween(from, Qt.point(from.x + 40, from.y + 30))
            compare(moves.count, 1)
            const keys = moves.signalArguments[0][0]
            for (const key of ["c3", "every", "find", "reroute", "click", "log"])
                verify(keys.indexOf(key) >= 0, key)
            verify(keys.indexOf("fTap") < 0)
            fuzzyCompare(moves.signalArguments[0][1], 40, 0.5)
            fuzzyCompare(moves.signalArguments[0][2], 30, 0.5)
        }

        function test_inlineEditorsEmitTheRawValue() {
            const wait = findChild(canvas, "bpNode_wait")
            mouseClick(chipOf("wait", "time"))
            const input = findChild(wait, "pinInput")
            tryVerify(() => input.activeFocus)
            compare(input.text, "0.3")
            keyClick("1")
            keyClick(Qt.Key_Period)
            keyClick("5")
            keyClick(Qt.Key_Return)
            compare(values.count, 1)
            compare(argsOf(values, 0), ["wait", "time", 1500])
            mouseClick(chipOf("moveOff", "on"))
            compare(values.count, 2)
            compare(argsOf(values, 1), ["moveOff", "on", true])
            mouseClick(chipOf("find", "which"))
            const choices = findChild(canvas, "bpChoices")
            tryVerify(() => choices.opened)
            const option = findChild(choices.contentItem, "pinChoice_first")
            verify(option !== null && option.visible)
            mouseClick(option)
            compare(values.count, 3)
            compare(argsOf(values, 2), ["find", "which", "first"])
        }

        function test_keyEditorCapturesAName() {
            mouseClick(chipOf("pressKey", "key"))
            keyClick(Qt.Key_G)
            compare(values.count, 1)
            compare(argsOf(values, 0), ["pressKey", "key", "KeyG"])
        }

        function test_optionalPinsHideBehindMore() {
            const find = findChild(canvas, "bpNode_find")
            const more = findChild(find, "bpMore_find")
            verify(more.visible)
            const name = "bpPin_find_threshold"
            const hidden = () => {
                const stack = [find]
                while (stack.length > 0) {
                    const item = stack.pop()
                    if (item.objectName === name && item.visible)
                        return false
                    for (const child of item.children)
                        stack.push(child)
                }
                return true
            }
            verify(hidden())
            const before = find.height
            mouseClick(more)
            verify(!hidden())
            verify(find.height > before)
        }

        function test_zoomStaysWithinItsRange() {
            for (let step = 0; step < 30; ++step)
                mouseWheel(canvas, 1120, 600, 0, 120)
            compare(canvas.zoom, canvas.maximumZoom)
            for (let step = 0; step < 60; ++step)
                mouseWheel(canvas, 1120, 600, 0, -120)
            compare(canvas.zoom, canvas.minimumZoom)
            tryVerify(() => views.count > 0)
            compare(canvas.viewState.zoom, canvas.minimumZoom)
            const zoomIn = findChild(canvas, "bpZoomIn")
            for (let step = 0; step < 12; ++step)
                mouseClick(zoomIn)
            compare(canvas.zoom, canvas.maximumZoom)
            verify(!zoomIn.enabled)
            mouseClick(findChild(canvas, "bpZoomReset"))
            compare(canvas.zoom, 1)
        }

        function test_wheelKeepsThePointUnderTheCursor() {
            const at = Qt.point(1120, 600)
            const before = Qt.point(canvas.viewState.x + at.x / canvas.zoom, canvas.viewState.y + at.y / canvas.zoom)
            mouseWheel(canvas, at.x, at.y, 0, 120)
            tryVerify(() => views.count > 0)
            const state = canvas.viewState
            fuzzyCompare(state.x + at.x / state.zoom, before.x, 0.01)
            fuzzyCompare(state.y + at.y / state.zoom, before.y, 0.01)
        }

        function test_fitAndFrameChangeTheView() {
            root.storedView = { x: 600, y: 500, zoom: 1.5 }
            canvas.fit()
            tryVerify(() => views.count > 0 && !canvas.animating)
            verify(canvas.viewState.zoom < 1)
            verify(canvas.viewState.x < 600)
            views.clear()
            canvas.frame(["find"])
            tryVerify(() => views.count > 0 && !canvas.animating)
            compare(canvas.viewState.zoom, 1)
            const find = findChild(canvas, "bpNode_find")
            fuzzyCompare(canvas.viewState.x + canvas.width / 2, find.x + find.width / 2, 1)
            fuzzyCompare(canvas.viewState.y + canvas.height / 2, find.y + find.height / 2, 1)
        }

        function test_r10_revealTopLeftKeepsTheZoomAndShowsTheTopLeft() {
            root.storedView = { x: 800, y: 600, zoom: 1.5 }
            wait(0)
            canvas.revealTopLeft()
            tryVerify(() => views.count > 0)
            compare(canvas.viewState.zoom, 1.5)
            fuzzyCompare((40 - canvas.viewState.x) * canvas.viewState.zoom, Theme.space.xl, 0.01)
            fuzzyCompare((60 - canvas.viewState.y) * canvas.viewState.zoom, Theme.space.xl, 0.01)
        }

        function test_r10_aHeaderKeepsAGapBetweenItsIconAndTitle() {
            canvas.graph = mock.eventGraph()
            const icon = findChild(canvas, "bpNodeIcon_fTap")
            const title = findChild(canvas, "bpNodeTitle_fTap")
            verify(icon !== null && title !== null)
            tryVerify(() => icon.visible && icon.width > 0)
            const iconBox = icon.mapToItem(title.parent, 0, 0)
            fuzzyCompare(title.x - (iconBox.x + icon.width), Theme.space.xs + Theme.space.xxs, 0.5)
            fuzzyCompare(iconBox.y + icon.height / 2, title.y + title.height / 2, 1)
        }

        function test_doubleClickOnAWireAsksForAReroute() {
            const spy = createTemporaryObject(spyComponent, root, { signalName: "rerouteRequested" })
            const wire = findChild(canvas, "bpWire_w1")
            const point = Qt.point((wire.curve.x0 + wire.curve.x1) / 2, (wire.curve.y0 + wire.curve.y1) / 2)
            mouseDoubleClickSequence(canvas, point.x, point.y)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], "w1")
        }

        function test_readOnlyGraphsOnlySelectAndCopy() {
            const graph = mock.eventGraph()
            graph.readOnly = true
            canvas.graph = graph
            const copies = createTemporaryObject(spyComponent, root, { signalName: "copyRequested" })
            dragBetween(centerOf(pinItem("pressKey", "exec", true)), centerOf(pinItem("log", "exec", false)))
            compare(connects.count, 0)
            const fTap = findChild(canvas, "bpNode_fTap")
            const from = fTap.mapToItem(canvas, fTap.width / 2, Theme.size.bpHeader / 2)
            dragBetween(from, Qt.point(from.x + 40, from.y + 40))
            compare(moves.count, 0)
            compare(canvas.selection, ["fTap"])
            keyClick(Qt.Key_Delete)
            compare(removals.count, 0)
            keyClick(Qt.Key_C, Qt.ControlModifier)
            compare(copies.count, 1)
            verify(!findChild(canvas, "bpArrange").visible)
        }

        function test_problemShowsTheBanner() {
            canvas.graph = mock.problemGraph()
            const banner = findChild(canvas, "bpProblem")
            verify(banner.visible)
            compare(banner.title, mock.problemGraph().problem)
        }

        function test_aWaitingNodeShowsItsClock() {
            const wait = findChild(canvas, "bpLatent_wait")
            verify(wait !== null)
            verify(wait.visible)
            verify(!findChild(canvas, "bpLatent_fTap").visible)
            verify(findChild(canvas, "bpLatent_find").visible)
        }

        function test_aNodeThatIsNotConnectedLooksLikeAnyOther() {
            const flash = findChild(canvas, "bpNode_flash")
            compare(flash.opacity, 1)
            verify(findChild(canvas, "bpDead_flash") === null)
            compare(findChild(canvas, "bpNode_pick").opacity, 1)
        }

        function test_aFixedBlockDoesNotMoveOnItsOwn() {
            canvas.graph = mock.controlGraph()
            wait(0)
            const fixed = findChild(canvas, "bpNode_cfDefault")
            const from = fixed.mapToItem(canvas, fixed.width / 2, Theme.size.bpHeader / 2)
            dragBetween(from, Qt.point(from.x + 60, from.y + 40))
            compare(moves.count, 0)
            compare(canvas.selection, ["cfDefault"])
            const event = findChild(canvas, "bpNode_cfDown")
            mouseClick(event, event.width / 2, Theme.size.bpHeader / 2, Qt.LeftButton, Qt.ControlModifier)
            compare(canvas.selection.length, 2)
            const start = event.mapToItem(canvas, event.width / 2, Theme.size.bpHeader / 2)
            dragBetween(start, Qt.point(start.x + 40, start.y + 24))
            compare(moves.count, 1)
            verify(moves.signalArguments[0][0].indexOf("cfDefault") >= 0)
        }

        function test_controlFAsksForTheFindBar() {
            const finds = createTemporaryObject(spyComponent, root, { signalName: "findRequested" })
            keyClick(Qt.Key_F, Qt.ControlModifier)
            compare(finds.count, 1)
        }

        function test_controlShiftFAsksToFindInEveryBlueprint() {
            keyClick(Qt.Key_F, Qt.ControlModifier | Qt.ShiftModifier)
            compare(profileFinds.count, 1)
        }

        function test_aFavoriteBlockComesFirstAndItsStarCanBeToggled() {
            canvas.favorites = ["wait"]
            const picker = canvas.picker
            picker.show(10, 10, 100, 100, "", "", "")
            tryVerify(() => picker.opened)
            const rows = picker.rows
            verify(rows.length > 2)
            compare(rows[0].kind, "heading")
            compare(rows[0].title, "Favorites")
            compare(rows[1].kind, "item")
            compare(rows[1].item.id, "wait")
            const list = findChild(picker.contentItem, "bpPickerList")
            const star = findChild(list, "bpPickerStar_wait")
            verify(star !== null)
            verify(star.visible)
            mouseClick(star)
            compare(favorites.count, 1)
            compare(favorites.signalArguments[0][0], "wait")
            keyClick(Qt.Key_Escape)
            tryVerify(() => !picker.opened)
            canvas.favorites = []
        }

        function test_shiftAAsksToAlignLeft() {
            root.selectionKeys = ["fTap", "pick"]
            wait(0)
            keyClick(Qt.Key_A, Qt.ShiftModifier)
            compare(alignments.count, 1)
            compare(argsOf(alignments, 0)[1], "left")
        }

        function test_qStraightensTheWireBetweenTwoSelectedBlocks() {
            const from = centerOf(pinItem("aiming", "value", true))
            const to = centerOf(pinItem("branch", "cond", false))
            root.selectionKeys = ["aiming", "branch"]
            wait(0)
            keyClick(Qt.Key_Q)
            compare(moves.count, 1)
            const moved = argsOf(moves, 0)
            compare(moved[0], ["branch"])
            compare(moved[1], 0)
            fuzzyCompare(moved[2], from.y - to.y, 1)
        }

        function test_rightClickingAnOutputPinOffersToWatchIt() {
            const pin = pinItem("find", "pos", true)
            mouseClick(pin, pin.width / 2, pin.height / 2, Qt.RightButton)
            const menu = findChild(canvas, "bpPinMenu")
            verify(menu !== null)
            tryVerify(() => menu.visible)
            compare(findChild(menu.contentItem, "bpPinPromote").visible, false)
            const item = findChild(menu.contentItem, "bpPinWatch")
            verify(item.visible)
            mouseClick(item)
            compare(watches.count, 1)
            compare(watches.signalArguments[0][0], "find")
            compare(watches.signalArguments[0][1], "pos")
        }

        function test_revealNodeWaitsForThePageAndCentresIt() {
            canvas.graph = { key: "other", kind: "events", nodes: [], wires: [], comments: [] }
            canvas.revealNode("find")
            compare(canvas.pendingFocus, "find")
            canvas.graph = mock.eventGraph()
            tryVerify(() => canvas.pendingFocus === "" && !canvas.animating)
            const find = findChild(canvas, "bpNode_find")
            fuzzyCompare(canvas.viewState.x + canvas.width / 2, find.x + find.width / 2, 1)
            fuzzyCompare(canvas.viewState.y + canvas.height / 2, find.y + find.height / 2, 1)
        }

        function test_aNoticeShowsOverTheCanvas() {
            canvas.showToast("这个执行出口已经连着一根线，自动插入了“序列”")
            const toast = findChild(canvas, "bpToast")
            verify(toast !== null)
            tryVerify(() => toast.opened)
            compare(findChild(toast.contentItem, "message").text, "这个执行出口已经连着一根线，自动插入了“序列”")
            toast.close()
            tryVerify(() => !toast.opened)
        }

        function test_debuggingFadesWhatWasNotReachedAndShowsValues() {
            canvas.reached = ["every", "find"]
            canvas.debugging = true
            canvas.pausedNode = "find"
            canvas.pinValues = { find: { found: "是", pos: "(1712, 880)" } }
            compare(findChild(canvas, "bpNode_find").opacity, 1)
            compare(findChild(canvas, "bpNode_fTap").opacity, Theme.fadedOpacity)
            verify(findChild(canvas, "bpPaused_find").visible)
            const bubble = findChild(canvas, "bpBubble")
            verify(bubble.visible)
            const lines = findChild(bubble, "bpBubbleText")
            verify(lines !== null)
            verify(lines.text.indexOf("(1712, 880)") >= 0)
            verify(bubble.width > lines.implicitWidth)
            verify(findChild(canvas, "bpValue_find_pos").visible)
            canvas.pulse("find", "w12")
            verify(canvas.animating || Theme.reducedMotion)
            tryVerify(() => !canvas.animating, 5000)
            canvas.debugging = false
            canvas.pausedNode = ""
            canvas.pinValues = {}
            canvas.reached = []
            compare(findChild(canvas, "bpNode_fTap").opacity, 1)
            verify(!bubble.visible)
            tryVerify(() => findChild(bubble, "bpBubbleText") === null)
        }

        function test_keysAskForTheirCommands() {
            const fTap = findChild(canvas, "bpNode_fTap")
            mouseClick(fTap, fTap.width / 2, Theme.size.bpHeader / 2)
            const duplicates = createTemporaryObject(spyComponent, root, { signalName: "duplicateRequested" })
            const comments = createTemporaryObject(spyComponent, root, { signalName: "commentRequested" })
            const breakpoints = createTemporaryObject(spyComponent, root, { signalName: "breakpointToggled" })
            const pastes = createTemporaryObject(spyComponent, root, { signalName: "pasteRequested" })
            keyClick(Qt.Key_D, Qt.ControlModifier)
            keyClick(Qt.Key_C)
            keyClick(Qt.Key_F9)
            keyClick(Qt.Key_V, Qt.ControlModifier)
            compare(duplicates.count, 1)
            compare(duplicates.signalArguments[0][0], ["fTap"])
            compare(comments.count, 1)
            compare(breakpoints.count, 1)
            compare(breakpoints.signalArguments[0][0], "fTap")
            compare(pastes.count, 1)
        }

        function test_r10_controlZAsksToUndoAndControlYOrShiftControlZToRedo() {
            const undos = createTemporaryObject(spyComponent, root, { signalName: "undoRequested" })
            const redos = createTemporaryObject(spyComponent, root, { signalName: "redoRequested" })
            canvas.forceActiveFocus()
            keyClick(Qt.Key_Z, Qt.ControlModifier)
            compare(undos.count, 1)
            keyClick(Qt.Key_Y, Qt.ControlModifier)
            compare(redos.count, 1)
            keyClick(Qt.Key_Z, Qt.ControlModifier | Qt.ShiftModifier)
            compare(redos.count, 2)
            const readOnly = mock.eventGraph()
            readOnly.readOnly = true
            canvas.graph = readOnly
            keyClick(Qt.Key_Z, Qt.ControlModifier)
            compare(undos.count, 1)
        }

        function test_eachPageBringsBackItsOwnView() {
            canvas.graph = mock.eventGraph()
            root.storedView = { x: 100, y: 50, zoom: 1.5 }
            compare(canvas.zoom, 1.5)
            let tap = findChild(canvas, "bpNode_fTap")
            let at = tap.mapToItem(canvas, 0, 0)
            fuzzyCompare(at.x, -90, 1)
            fuzzyCompare(at.y, 15, 1)

            canvas.graph = mock.controlGraph()
            root.storedView = { x: 0, y: 0, zoom: 1 }
            compare(canvas.zoom, 1)
            tryVerify(() => findChild(canvas, "bpNode_cfDown") !== null)
            const down = findChild(canvas, "bpNode_cfDown")
            verify(down !== null)
            compare(down.x, 40)
            compare(down.y, 60)

            canvas.graph = mock.eventGraph()
            root.storedView = { x: 100, y: 50, zoom: 1.5 }
            compare(canvas.zoom, 1.5)
            tryVerify(() => findChild(canvas, "bpNode_fTap") !== null)
            tap = findChild(canvas, "bpNode_fTap")
            at = tap.mapToItem(canvas, 0, 0)
            fuzzyCompare(at.x, -90, 1)
            fuzzyCompare(at.y, 15, 1)
        }

        function test_draggingAFloatingNodeOntoAWireInsertsIt() {
            const wire = findChild(canvas, "bpWire_w1")
            const point = Qt.point((wire.curve.x0 + wire.curve.x1) / 2, (wire.curve.y0 + wire.curve.y1) / 2)
            const flash = findChild(canvas, "bpNode_flash")
            const from = flash.mapToItem(canvas, flash.width / 2, Theme.size.bpHeader / 2)
            press(from)
            glide(from, point)
            const highlight = findChild(canvas, "bpInsertWire")
            tryVerify(() => highlight.visible)
            mouseRelease(canvas, point.x, point.y, Qt.LeftButton, Qt.NoModifier)
            compare(inserts.count, 1)
            compare(argsOf(inserts, 0), ["w1", "flash"])
            compare(moves.count, 0)
            verify(!highlight.visible)
            verify(mock.graph.wires.some(entry => entry.from === "flash" && entry.to === "pick"))
        }

        function test_theWireMenuInsertsABlock() {
            const wire = findChild(canvas, "bpWire_w1")
            const point = Qt.point((wire.curve.x0 + wire.curve.x1) / 2, (wire.curve.y0 + wire.curve.y1) / 2)
            mouseClick(canvas, point.x, point.y, Qt.RightButton)
            const menu = findChild(canvas, "bpWireMenu")
            tryVerify(() => menu.opened)
            const item = findChild(menu.contentItem, "bpMenuInsert") ?? findChild(canvas, "bpMenuInsert")
            verify(item !== null && item.visible)
            mouseClick(item)
            tryVerify(() => canvas.picker.opened)
            compare(canvas.picker.fromNode, "fTap")
            compare(canvas.picker.fromPin, "exec")
            const row = findChild(canvas.picker.contentItem, "bpPickerItem_wait")
            verify(row !== null)
            mouseClick(row)
            compare(additions.count, 1)
            compare(additions.signalArguments[0][0], "wait")
            compare(additions.signalArguments[0][3], "fTap")
            compare(additions.signalArguments[0][4], "exec")
        }

        function test_aBlockWhoseComponentWasDeletedOffersReplaceAndDelete() {
            const warned = mock.block("gone", "action", "action", "pointer", "按住 · 按住", 40, 60,
                                      [mock.exec("exec", "")], [mock.exec("exec", "")],
                                      { problem: "Cannot find the component “Hold 6”: it was deleted",
                                        fix: "missing", fixControl: "hold6" })
            canvas.graph = { key: "", kind: "events", title: "", readOnly: false, nodes: [warned], wires: [],
                             comments: [], problem: "", problemLine: 0 }
            const replaces = createTemporaryObject(spyComponent, root, { signalName: "fixReplaceRequested" })
            const deletes = createTemporaryObject(spyComponent, root, { signalName: "fixDeleteRequested" })
            const replace = findChild(canvas, "bpFixReplace_gone")
            const remove = findChild(canvas, "bpFixDelete_gone")
            verify(replace !== null, "replace button")
            verify(remove !== null, "delete button")
            verify(replace.visible)
            verify(remove.visible)
            compare(findChild(canvas, "bpNode_gone").Accessible.description,
                    "Cannot find the component “Hold 6”: it was deleted")
            mouseClick(replace)
            compare(replaces.count, 1)
            compare(replaces.signalArguments[0][0], "gone")
            compare(replaces.signalArguments[0][1], "hold6")
            mouseClick(remove)
            compare(deletes.count, 1)
            compare(deletes.signalArguments[0][0], "gone")
        }

        function test_r10_pressingEmptyCanvasClearsTheSelectionAtOnce() {
            const fTap = findChild(canvas, "bpNode_fTap")
            mouseClick(fTap, fTap.width / 2, Theme.size.bpHeader / 2)
            compare(canvas.selection, ["fTap"])
            mousePress(canvas, 1120, 600)
            compare(canvas.selection, [])
            mouseRelease(canvas, 1120, 600)
            compare(canvas.selection, [])
        }

        function test_r10_keepInViewScrollsABlockBackIntoSight() {
            root.storedView = { x: 2000, y: 0, zoom: 1 }
            wait(0)
            views.clear()
            moves.clear()
            canvas.keepInView("fTap")
            compare(moves.count, 0)
            tryVerify(() => views.count == 1)
            compare(canvas.viewState.x, 40)
            compare(canvas.viewState.y, 0)
        }

        function test_r10_aPinIsStillReachableWhenZoomedOut() {
            root.storedView = { x: 0, y: 0, zoom: 0.5 }
            wait(0)
            const from = centerOf(pinItem("pressKey", "exec", true))
            const to = centerOf(pinItem("log", "exec", false))
            dragBetween(Qt.point(from.x + 7, from.y), to)
            compare(connects.count, 1)
            compare(argsOf(connects, 0), ["pressKey", "exec", "log", "exec"])
        }

        function test_r10_theNearestPinTakesThePressWhenTheAreasOverlap() {
            root.storedView = { x: 0, y: 0, zoom: 0.5 }
            wait(0)
            const yes = centerOf(pinItem("branch", "yes", true))
            const to = centerOf(pinItem("log", "exec", false))
            dragBetween(Qt.point(yes.x, yes.y + 5), to)
            compare(connects.count, 1)
            compare(argsOf(connects, 0), ["branch", "yes", "log", "exec"])
        }

        function test_r10_rightAndMiddleDragPanTheCanvas() {
            mousePress(canvas, 1120, 600, Qt.RightButton)
            for (let step = 1; step <= 4; ++step)
                mouseMove(canvas, 1120 - step * 10, 600 - step * 5, -1, Qt.RightButton)
            mouseRelease(canvas, 1080, 580, Qt.RightButton)
            tryVerify(() => views.count > 0)
            compare(canvas.viewState.x, 40)
            compare(canvas.viewState.y, 20)
            verify(!canvas.picker.opened)

            root.storedView = { x: 0, y: 0, zoom: 1 }
            wait(0)
            mousePress(canvas, 600, 400, Qt.MiddleButton)
            for (let step = 1; step <= 4; ++step)
                mouseMove(canvas, 600 + step * 10, 400, -1, Qt.MiddleButton)
            mouseRelease(canvas, 640, 400, Qt.MiddleButton)
            compare(canvas.viewState.x, -40)
            compare(canvas.viewState.y, 0)
        }

        function test_r10_draggingOverABlockRevealsItsHiddenPins() {
            const find = findChild(canvas, "bpNode_find")
            const before = find.height
            const hidden = () => {
                const pin = findChild(find, "bpPin_find_threshold")
                return pin === null || !pin.visible
            }
            verify(hidden())
            const from = centerOf(pinItem("pressKey", "exec", true))
            const to = find.mapToItem(canvas, find.width / 2, find.height / 2)
            press(from)
            glide(from, to)
            tryVerify(() => find.height > before)
            verify(!hidden())
            mouseRelease(canvas, to.x, to.y)
        }

        function test_r10_aBlockWithoutADefinitionHasTheMenuItemGreyedOut() {
            let callable = true
            canvas.definitionOf = key => key === "call" && callable ? ({ kind: "page", page: "f1" }) : ({})
            const call = mock.block("call", "action", "action", "puzzle", "一套连招 · 调用", 200, 200,
                                    [mock.exec("exec", "")], [mock.exec("exec", "")])
            const math = mock.block("math", "pure", "math", "plus", "加", 520, 200,
                                    [mock.pin("a", "A", "number", {}), mock.pin("b", "B", "number", {})],
                                    [mock.pin("result", "", "number")])
            canvas.graph = { key: "", kind: "events", title: "主页", readOnly: false, nodes: [call, math],
                             wires: [], comments: [], problem: "", problemLine: 0 }

            const callNode = findChild(canvas, "bpNode_call")
            verify(callNode !== null)
            mouseClick(callNode, callNode.width / 2, Theme.size.bpHeader / 2, Qt.RightButton)
            const menu = findChild(canvas, "bpNodeMenu")
            tryVerify(() => menu.opened)
            const item = findChild(menu.contentItem, "bpMenuDefinition") ?? findChild(canvas, "bpMenuDefinition")
            verify(item !== null)
            compare(menu.target, "call")
            verify(item.visible)
            verify(item.enabled)
            compare(item.shortcut, "Alt+G")
            menu.close()
            tryVerify(() => !menu.visible)

            callable = false
            mouseClick(callNode, callNode.width / 2, Theme.size.bpHeader / 2, Qt.RightButton)
            tryVerify(() => menu.opened)
            compare(menu.target, "call")
            verify(!item.enabled)
            menu.close()
            tryVerify(() => !menu.visible)

            const mathNode = findChild(canvas, "bpNode_math")
            verify(mathNode !== null)
            mouseClick(mathNode, mathNode.width / 2, Theme.size.bpHeader / 2, Qt.RightButton)
            tryVerify(() => menu.opened)
            compare(menu.target, "math")
            verify(item.visible)
            verify(!item.enabled)
            menu.close()
            tryVerify(() => !menu.visible)
        }

        function alignmentEntry(menu, alignment) {
            for (let at = 0; at < menu.count; ++at) {
                const item = menu.itemAt(at)
                if (item !== null && item.subMenu === alignment)
                    return item
            }
            return null
        }

        function test_R11_theAlignmentSubmenuIsInTheBlockMenuAndWorksOnlyForSeveralBlocks() {
            root.selectionKeys = ["aiming", "branch"]
            wait(0)
            const branch = findChild(canvas, "bpNode_branch")
            verify(branch !== null)
            mouseClick(branch, branch.width / 2, Theme.size.bpHeader / 2, Qt.RightButton)
            const menu = findChild(canvas, "bpNodeMenu")
            tryVerify(() => menu.opened)
            const alignment = findChild(canvas, "bpMenuAlignment")
            verify(alignment !== null)
            const entry = alignmentEntry(menu, alignment)
            verify(entry !== null)
            verify(entry.visible)
            verify(entry.enabled)
            compare(entry.shownIcon, "align-start-vertical")
            menu.close()
            tryVerify(() => !menu.visible)

            root.selectionKeys = ["branch"]
            wait(0)
            mouseClick(branch, branch.width / 2, Theme.size.bpHeader / 2, Qt.RightButton)
            tryVerify(() => menu.opened)
            verify(!alignmentEntry(menu, alignment).enabled)
            menu.close()
            tryVerify(() => !menu.visible)
        }

        function test_r10_altGGoesToTheDefinitionOfTheSelectedBlock() {
            canvas.definitionOf = key => ({ kind: "page", page: "f1" })
            const call = mock.block("call", "action", "action", "puzzle", "一套连招 · 调用", 200, 200,
                                    [mock.exec("exec", "")], [mock.exec("exec", "")])
            canvas.graph = { key: "", kind: "events", title: "主页", readOnly: false, nodes: [call], wires: [],
                             comments: [], problem: "", problemLine: 0 }
            const opened = createTemporaryObject(spyComponent, root, { signalName: "opened" })
            root.selectionKeys = ["call"]
            canvas.forceActiveFocus()
            keyClick(Qt.Key_G, Qt.AltModifier)
            compare(opened.count, 1)
            compare(opened.signalArguments[0][0], "call")
            canvas.definitionOf = null
        }

        function test_r10_doubleClickingAFunctionCallAsksForItsDefinition() {
            canvas.definitionOf = key => ({ kind: "page", page: "f1" })
            const call = mock.block("call", "action", "action", "puzzle", "一套连招 · 调用", 200, 200,
                                    [mock.exec("exec", "")], [mock.exec("exec", "")])
            canvas.graph = { key: "", kind: "events", title: "主页", readOnly: false, nodes: [call], wires: [],
                             comments: [], problem: "", problemLine: 0 }
            const opened = createTemporaryObject(spyComponent, root, { signalName: "opened" })
            const node = findChild(canvas, "bpNode_call")
            verify(node !== null)
            mouseDoubleClickSequence(node, node.width / 2, Theme.size.bpHeader / 2)
            compare(opened.count, 1)
            compare(opened.signalArguments[0][0], "call")
            canvas.definitionOf = null
        }

        function test_r10_doubleClickingACustomEventCallAMacroAMachineAndACodeBlockGoesToItsDefinition() {
            canvas.definitionOf = key => ({ kind: "page", page: "f1" })
            const nodes = [
                mock.block("eventCall", "action", "action", "zap", "调用 新事件", 200, 200, [mock.exec("exec", "")],
                           [mock.exec("exec", "")]),
                mock.block("macroCall", "macro", "custom", "layout-grid", "新宏", 200, 320, [mock.exec("exec", "")],
                           [mock.exec("exec", "")]),
                mock.block("machine", "action", "flow", "workflow", "状态机", 200, 440, [mock.exec("exec", "")],
                           [mock.exec("exec", "")]),
                mock.block("codeCall", "action", "code", "code-xml", "Add Two · 代码", 200, 560,
                           [mock.exec("exec", "")], [mock.exec("exec", "")])
            ]
            canvas.graph = { key: "", kind: "events", title: "主页", readOnly: false, nodes: nodes, wires: [],
                             comments: [], problem: "", problemLine: 0 }
            const opened = createTemporaryObject(spyComponent, root, { signalName: "opened" })
            for (const key of ["eventCall", "macroCall", "machine", "codeCall"]) {
                const node = findChild(canvas, "bpNode_" + key)
                verify(node !== null, key)
                mouseDoubleClickSequence(node, node.width / 2, Theme.size.bpHeader / 2)
            }
            compare(opened.count, 4)
            const keys = opened.signalArguments.map(args => args[0])
            compare(keys, ["eventCall", "macroCall", "machine", "codeCall"])
            canvas.definitionOf = null
        }

        function test_r10_aCodeStructValueConnectsFromMakeToBreak() {
            const make = mock.block("make", "pure", "pure", "square", "构建 Score", 200, 200,
                                    [mock.pin("name", "名字", "text", { editor: "text", value: "Ada", raw: "Ada" }),
                                     mock.pin("points", "分数", "float", { editor: "number", value: "3", raw: 3 })],
                                    [mock.pin("value", "", "struct:code:Score", {})])
            const split = mock.block("split", "pure", "pure", "square", "拆分 Score", 560, 200,
                                     [mock.pin("value", "Score", "struct:code:Score", {})],
                                     [mock.pin("name", "名字", "text", {}),
                                      mock.pin("points", "分数", "float", {})])
            const graph = { key: "", kind: "events", title: "主页", readOnly: false, nodes: [make, split], wires: [],
                            comments: [], problem: "", problemLine: 0 }
            mock.graphs = Object.assign({}, mock.graphs, { "code-struct": graph })
            mock.page = "code-struct"
            canvas.graph = mock.graph
            wait(0)
            const out = pinItem("make", "value", true)
            const into = pinItem("split", "value", false)
            compare(out.Accessible.name, "Output: value")
            compare(into.Accessible.name, "Input: Score")
            dragBetween(centerOf(out), centerOf(into))
            compare(connects.count, 1)
            compare(argsOf(connects, 0), ["make", "value", "split", "value"])
            mock.page = ""
        }

        Component {
            id: spyComponent

            SignalSpy {
                target: canvas
            }
        }

        function test_r10_aPinThatIsAlwaysShownIsInTheTreeEvenWhenEmpty() {
            const add = mock.block("add", "pure", "pure", "sliders-horizontal", "加", 200, 200,
                                   [mock.pin("a", "A", "any", { optional: true, alwaysShown: true, editor: "number" }),
                                    mock.pin("b", "B", "any", { optional: true, alwaysShown: true, editor: "number" })],
                                   [mock.pin("result", "结果", "any", {})])
            canvas.graph = { key: "", kind: "events", title: "主页", readOnly: false, nodes: [add], wires: [],
                             comments: [], problem: "", problemLine: 0 }
            wait(0)
            compare(pinItem("add", "a", false).Accessible.name, "Input: A")
            compare(pinItem("add", "b", false).Accessible.name, "Input: B")
            const more = findChild(findChild(canvas, "bpNode_add"), "bpMore_add")
            verify(more !== null)
            verify(!more.visible)
        }

        function test_r10_aGhostBlockIsFadedUntilABlockConnectsToIt() {
            const ghost = Object.assign(mock.block("ghostTurn", "event", "event", "mouse", "视角 · 开始转动", 200, 200,
                                                   [], [mock.exec("exec", "")]),
                                       { ghost: true })
            const real = mock.block("realTurn", "event", "event", "mouse", "视角 · 结束转动", 200, 380,
                                    [], [mock.exec("exec", "")])
            canvas.graph = { key: "", kind: "events", title: "主页", readOnly: false, nodes: [ghost, real], wires: [],
                             comments: [], problem: "", problemLine: 0 }
            wait(0)
            const faded = findChild(canvas, "bpNode_ghostTurn")
            verify(faded !== null)
            compare(faded.opacity, Theme.fadedOpacity)
            verify(faded.opacity < 1)
            const plain = findChild(canvas, "bpNode_realTurn")
            verify(plain !== null)
            compare(plain.opacity, 1)
        }
    }
}
