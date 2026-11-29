import QtQuick
import QtTest
import GameScrcpy.Theme

Item {
    id: root

    width: 480
    height: 800

    property var nodeSource: null

    Component {
        id: hostMaker

        QtObject {
            id: panelHost

            property var tree: null
            property var sent: []

            signal committing()

            function send(kind, id, value) {
                panelHost.sent = panelHost.sent.concat([[kind, id, value]])
            }

            function release() {
            }
        }
    }

    TestCase {
        name: "ExtensionUi"
        when: windowShown

        function initTestCase() {
            root.nodeSource = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/extui/UiNode.qml"))
            verify(root.nodeSource !== null)
            compare(root.nodeSource.status, Component.Ready, root.nodeSource.errorString())
        }

        function init() {
            failOnWarning(/.?/)
        }

        function make(tree) {
            const host = hostMaker.createObject(root)
            host.tree = tree
            const node = root.nodeSource.createObject(root, { host: host, width: 320 })
            verify(node !== null)
            wait(0)
            return node
        }

        function settle(node) {
            tryVerify(() => node.implicitHeight > 0, 2000)
            waitForPolish(node)
            wait(0)
            return node
        }

        function drop(node) {
            const host = node.host
            node.destroy()
            wait(0)
            host.destroy()
        }

        function cells(node) {
            for (let at = 0; at < node.children.length; ++at) {
                const stack = node.children[at]
                if (stack.item === undefined || stack.item === null)
                    continue
                const found = []
                for (let inside = 0; inside < stack.item.children.length; ++inside) {
                    const each = stack.item.children[inside]
                    if (each.item !== undefined && each.width > 0 && each.height > 0)
                        found.push(each)
                }
                return found
            }
            return []
        }

        function gapDown(node, first, second) {
            const all = cells(node)
            verify(all.length > second)
            return all[second].y - (all[first].y + all[first].height)
        }

        function gapAcross(node, first, second) {
            const all = cells(node)
            verify(all.length > second)
            return all[second].x - (all[first].x + all[first].width)
        }

        function spanDown(node) {
            const all = cells(node)
            verify(all.length > 1)
            return all[all.length - 1].y - (all[0].y + all[0].height)
        }

        function spanAcross(node) {
            const all = cells(node)
            verify(all.length > 1)
            return all[all.length - 1].x - (all[0].x + all[0].width)
        }

        function test_r9_emptyTextBetweenTwoTextsKeepsTheGap() {
            const pair = settle(make({ type: "column", children: [{ type: "text", text: "Above" },
                                                                  { type: "text", text: "Below" }] }))
            const blank = make({ type: "text", text: "" })
            const filled = settle(make({ type: "column", children: [{ type: "text", text: "Above" },
                                                                    { type: "text", text: "" },
                                                                    { type: "text", text: "Below" }] }))
            compare(blank.visible, false)
            compare(blank.implicitHeight, 0)
            compare(pair.visible, true)
            compare(gapDown(pair, 0, 1), Theme.space.md)
            compare(spanDown(filled), spanDown(pair))
            compare(gapDown(filled, 0, 1), Theme.space.md)
            compare(filled.implicitHeight, pair.implicitHeight)
            drop(blank)
            drop(filled)
            drop(pair)
        }

        function test_r9_groupOfEmptyChildrenIsNotShown() {
            const hollow = make({ type: "group", children: [{ type: "text", text: "" },
                                                            { type: "column", children: [{ type: "text", text: "" }] },
                                                            { type: "row", children: [] }] })
            compare(hollow.visible, false)
            compare(hollow.implicitHeight, 0)
            const titled = settle(make({ type: "group", title: "Settings", children: [{ type: "text", text: "" }] }))
            compare(titled.visible, true)
            verify(titled.implicitHeight > 0)
            drop(hollow)
            drop(titled)
        }

        function test_r9_nodesThatDrawNothingTakeNoRoom() {
            const hollow = [{ type: "list", id: "rounds", items: [] },
                            { type: "steps", steps: [] },
                            { type: "keyValue", rows: [] },
                            { type: "image" },
                            { type: "canvas", width: 40, height: 40 },
                            { type: "column", children: [] },
                            { type: "row", children: [{ type: "text", text: "" }] }]
            for (const tree of hollow) {
                const node = make(tree)
                compare(node.visible, false)
                compare(node.implicitHeight, 0)
                drop(node)
            }
            const pair = settle(make({ type: "column", children: [{ type: "text", text: "Above" },
                                                                  { type: "text", text: "Below" }] }))
            const spaced = settle(make({ type: "column", children: [{ type: "text", text: "Above" }].concat(
                hollow, [{ type: "text", text: "Below" }]) }))
            compare(gapDown(spaced, 0, 1), Theme.space.md)
            compare(spanDown(spaced), spanDown(pair))
            compare(spaced.implicitHeight, pair.implicitHeight)
            drop(spaced)
            drop(pair)
        }

        function test_r9_rowSkipsTheCardThatShowsNothing() {
            const pair = settle(make({ type: "row", children: [{ type: "text", text: "One" },
                                                               { type: "text", text: "Two" }] }))
            const hollow = settle(make({ type: "row", children: [{ type: "text", text: "One" },
                                                                 { type: "group", children: [{ type: "text", text: "" }] },
                                                                 { type: "text", text: "Two" }] }))
            compare(gapAcross(pair, 0, 1), Theme.space.sm)
            compare(gapAcross(hollow, 0, 1), Theme.space.sm)
            compare(spanAcross(hollow), spanAcross(pair))
            compare(hollow.implicitHeight, pair.implicitHeight)
            drop(hollow)
            drop(pair)
        }

        function test_r9_whatStillDrawsKeepsItsRoom() {
            const bar = settle(make({ type: "progress" }))
            compare(bar.visible, true)
            const table = settle(make({ type: "table", columns: ["Name"], rows: [] }))
            compare(table.visible, true)
            verify(table.implicitHeight >= Theme.size.listRow)
            const chart = settle(make({ type: "chart" }))
            compare(chart.visible, true)
            drop(bar)
            drop(table)
            drop(chart)
        }

        function settledGaps(node, count) {
            const all = cells(node)
            if (all.length !== count)
                return false
            for (let at = 1; at < all.length; ++at) {
                if (all[at].y - (all[at - 1].y + all[at - 1].height) !== Theme.space.md)
                    return false
            }
            return true
        }

        function test_r9_aTextThatGetsWordsShowsAgain() {
            const node = settle(make({ type: "column", children: [{ type: "text", text: "Above" },
                                                                  { type: "text", text: "" },
                                                                  { type: "text", text: "Below" }] }))
            compare(cells(node).length, 2)
            node.host.tree = { type: "column", children: [{ type: "text", text: "Above" },
                                                          { type: "text", text: "Middle" },
                                                          { type: "text", text: "Below" }] }
            tryVerify(() => settledGaps(node, 3), 2000)
            node.host.tree = { type: "column", children: [{ type: "text", text: "Above" },
                                                          { type: "text", text: "" },
                                                          { type: "text", text: "Below" }] }
            tryVerify(() => settledGaps(node, 2), 2000)
            drop(node)
        }

        function test_r9_separatorHasNoMarginOfItsOwn() {
            const rule = settle(make({ type: "separator" }))
            const pair = settle(make({ type: "column", children: [{ type: "text", text: "Above" },
                                                                  { type: "text", text: "Below" }] }))
            const split = settle(make({ type: "column", children: [{ type: "text", text: "Above" },
                                                                   { type: "separator" },
                                                                   { type: "text", text: "Below" }] }))
            compare(rule.implicitHeight, Theme.size.stroke)
            compare(gapDown(split, 0, 1), Theme.space.md)
            compare(gapDown(split, 1, 2), Theme.space.md)
            compare(split.implicitHeight, pair.implicitHeight + Theme.size.stroke + Theme.space.md)
            drop(split)
            drop(pair)
            drop(rule)
        }

        function test_r9_aClickCarriesTheTextTypedJustBefore() {
            const node = settle(make({ type: "column", children: [{ type: "field", id: "name", title: "Name", value: "Old" },
                                                                  { type: "button", id: "rename", title: "Rename" }] }))
            const field = findChild(node, "nodeField")
            const button = findChild(node, "nodeButton")
            verify(field !== null)
            verify(button !== null)
            mouseClick(field)
            tryVerify(() => field.activeFocus, 2000)
            field.selectAll()
            keyClick("n")
            keyClick("e")
            keyClick("w")
            compare(field.text, "new")
            compare(JSON.stringify(node.host.sent), "[]")
            mouseClick(button)
            compare(JSON.stringify(node.host.sent), JSON.stringify([["change", "name", "new"], ["click", "rename", null]]))
            mouseClick(button)
            compare(JSON.stringify(node.host.sent.slice(2)), JSON.stringify([["click", "rename", null]]))
            drop(node)
        }

        function test_r9_aClickCarriesTheNumberTypedJustBefore() {
            const node = settle(make({ type: "column", children: [{ type: "number", id: "rate", title: "Rate", value: 30,
                                                                    min: 1, max: 120 },
                                                                  { type: "button", id: "apply", title: "Apply" }] }))
            const number = findChild(node, "nodeNumber")
            const button = findChild(node, "nodeButton")
            verify(number !== null)
            verify(button !== null)
            mouseClick(number)
            tryVerify(() => number.activeFocus, 2000)
            number.selectAll()
            keyClick("6")
            keyClick("0")
            mouseClick(button)
            compare(JSON.stringify(node.host.sent), JSON.stringify([["change", "rate", 60], ["click", "apply", null]]))
            drop(node)
        }

        function test_R11_everyPartFollowsItsOwnValueAndSendsOneChange() {
            const node = settle(make({ type: "column", children: [
                { type: "field", id: "name", title: "Name", value: "Old" },
                { type: "number", id: "rate", title: "Rate", value: 30, min: 1, max: 120 },
                { type: "toggle", id: "flag", title: "Flag", value: false },
                { type: "choice", id: "pick", title: "Pick", value: "a",
                  options: [{ id: "a", title: "A" }, { id: "b", title: "B" }] },
                { type: "slider", id: "level", title: "Level", value: 20, min: 0, max: 100, step: 1 }
            ] }))
            const field = findChild(node, "nodeField")
            const number = findChild(node, "nodeNumber")
            const toggle = findChild(node, "nodeToggle")
            const choice = findChild(node, "nodeChoice")
            const slider = findChild(node, "nodeSlider")
            verify(field !== null)
            verify(number !== null)
            verify(toggle !== null)
            verify(choice !== null)
            verify(slider !== null)
            compare(field.value, "Old")
            compare(number.value, 30)
            compare(toggle.checked, false)
            compare(choice.currentIndex, 0)
            compare(slider.value, 20)

            node.host.tree = { type: "column", children: [
                { type: "field", id: "name", title: "Name", value: "New" },
                { type: "number", id: "rate", title: "Rate", value: 60, min: 1, max: 120 },
                { type: "toggle", id: "flag", title: "Flag", value: true },
                { type: "choice", id: "pick", title: "Pick", value: "b",
                  options: [{ id: "a", title: "A" }, { id: "b", title: "B" }] },
                { type: "slider", id: "level", title: "Level", value: 80, min: 0, max: 100, step: 1 }
            ] }
            tryCompare(field, "value", "New")
            tryCompare(number, "value", 60)
            tryCompare(toggle, "checked", true)
            tryCompare(choice, "currentIndex", 1)
            tryCompare(slider, "value", 80)
            compare(JSON.stringify(node.host.sent), "[]")
            drop(node)
        }

        function named(under, objectName, found) {
            for (let index = 0; index < under.children.length; ++index) {
                const child = under.children[index]
                if (child.objectName === objectName)
                    found.push(child)
                named(child, objectName, found)
            }
            return found
        }

        function test_R10_tableCellsSayWhatIsInThem() {
            const node = settle(make({ type: "table", columns: ["Name", "State"],
                                       rows: [["Device", "On"], ["Profile", "Off"]] }))
            const headers = named(node, "tableHeader", [])
            const body = named(node, "tableCell", [])
            compare(headers.length, 2)
            compare(body.length, 4)
            compare(headers[0].Accessible.role, Accessible.ColumnHeader)
            compare(headers[0].Accessible.name, "Name")
            compare(headers[1].Accessible.name, "State")
            compare(body[0].Accessible.role, Accessible.Cell)
            compare(body[0].Accessible.name, "Device")
            compare(body[3].Accessible.name, "Off")
            drop(node)
        }

        function test_R10_aCanvasWithoutShapesOrTitleTakesNoRoom() {
            const bare = make({ type: "canvas", width: 40, height: 40 })
            compare(bare.visible, false)
            compare(bare.implicitHeight, 0)
            const titled = settle(make({ type: "canvas", title: "Radar", width: 40, height: 40 }))
            compare(titled.visible, true)
            verify(titled.implicitHeight > 0)
            drop(bare)
            drop(titled)
        }

        function test_R10_anImageWithoutASourceTakesNoRoomEvenWithATitle() {
            const node = make({ type: "image", title: "Map" })
            compare(node.visible, false)
            compare(node.implicitHeight, 0)
            drop(node)
        }

        function test_R10_aGroupHidesAgainWhenItsLastChildEmpties() {
            const node = settle(make({ type: "group", children: [{ type: "text", text: "One" }] }))
            compare(node.visible, true)
            node.host.tree = { type: "group", children: [{ type: "text", text: "" }] }
            tryVerify(() => !node.visible, 2000)
            compare(node.implicitHeight, 0)
            node.host.tree = { type: "group", children: [{ type: "text", text: "Two" }] }
            tryVerify(() => node.visible, 2000)
            drop(node)
        }

        function test_R11_aTitledChartAndATitledToggleTakeTheirRoom() {
            const chart = settle(make({ type: "chart", title: "Speed" }))
            compare(chart.visible, true)
            verify(chart.implicitHeight >= Theme.size.extensionChart)
            const toggle = settle(make({ type: "toggle", title: "Wifi" }))
            compare(toggle.visible, true)
            verify(toggle.implicitHeight > 0)
            drop(toggle)
            drop(chart)
        }

        function test_R11_aCanvasTextShapePaintsWithAFontQtHas() {
            const canvas = settle(make({ type: "canvas", width: 120, height: 40,
                                         shapes: [{ kind: "text", x: 0, y: 0, text: "Level", size: "body" }] }))
            compare(canvas.visible, true)
            compare(canvas.implicitHeight, 40)
            drop(canvas)
        }

        function makeContextMenu(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/extui/UiContextMenu.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const area = component.createObject(root, {
                x: 40, y: 60, width: 400, height: 640,
                groups: [{ title: "Ext", extensionName: "Ext", logic: null,
                           items: [{ id: "one", title: "One" }, { id: "two", title: "Two" }] }]
            })
            verify(area !== null)
            return area
        }

        function verifyFits(area, menu, x, y): void {
            const win = root.Window.window
            const at = area.mapToItem(win.contentItem, x, y)
            verify(menu.width > 0 && menu.height > 0)
            verify(at.x >= menu.margins)
            verify(at.y >= menu.margins)
            verify(at.x + menu.width + menu.margins <= win.width,
                   "right edge " + (at.x + menu.width + menu.margins) + " of " + win.width)
            verify(at.y + menu.height + menu.margins <= win.height,
                   "bottom edge " + (at.y + menu.height + menu.margins) + " of " + win.height)
        }

        function test_R12_anExtensionContextMenuAskedToOpenWhileItClosesOpensAtTheNewSpot() {
            const area = makeContextMenu()
            const menu = findChild(area, "extensionMenu")
            verify(menu !== null)
            area.openAt(120, 140)
            tryCompare(menu, "opened", true)
            verifyFits(area, menu, 120, 140)
            fuzzyCompare(menu.x, 120, 0.5)
            fuzzyCompare(menu.y, 140, 0.5)
            area.close()
            verify(menu.visible)
            verify(!menu.opened)
            area.openAt(200, 320)
            tryCompare(menu, "opened", true)
            verifyFits(area, menu, 200, 320)
            fuzzyCompare(menu.x, 200, 0.5)
            fuzzyCompare(menu.y, 320, 0.5)
            area.close()
            tryCompare(menu, "visible", false)
            area.destroy()
        }
    }
}
