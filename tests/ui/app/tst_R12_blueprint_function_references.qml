import QtQuick
import QtTest
import GameScrcpy.App
import GameScrcpy.Theme

Item {
    id: root

    width: 600
    height: 400

    property var editor: null
    property var panelComponent: null
    property var editorComponent: null

    ScriptWorkbench {
        id: benchStub
    }

    ScriptDocument {
        id: doc

        bench: benchStub
    }

    Component.onCompleted: {
        doc.body = "alpha\ngamma\ndelta"
        doc.blueprintData = {
            count: 2,
            functionCount: 1,
            name: "open",
            functions: [{ line: 2, count: 2, name: "open" }],
            places: [],
            more: 0
        }
        editorComponent = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ScriptWorkbenchEditor.qml"))
        editor = editorComponent.createObject(root, { document: doc, width: root.width, height: root.height })
        panelComponent = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ScriptWorkbenchPanel.qml"))
    }

    TestCase {
        id: test

        name: "BlueprintFunctionReferences"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            doc.body = "alpha\ngamma\ndelta"
            doc.blueprintData = {
                count: 2,
                functionCount: 1,
                name: "open",
                functions: [{ line: 2, count: 2, name: "open" }],
                places: [],
                more: 0
            }
            doc.lineGaps = ({})
            root.editor.refreshBlueprintReferences()
            wait(10)
        }

        function test_R12_aReferenceHintSitsInTheGapAboveItsFunction() {
            tryVerify(() => Number(doc.lineGaps["1"] ?? 0) > 0)
            const code = findChild(root.editor, "code")
            const hint = findChild(root.editor, "blueprintReferenceHint")
            verify(code !== null)
            verify(hint !== null)
            verify(hint.visible)
            waitForItemPolished(hint)
            compare(hint.height, Theme.size.codeLine)
            compare(hint.y, code.y + root.editor.lineTop(1) + root.editor.lineHeightAt(1))
            compare(hint.y + hint.height, code.y + root.editor.lineTop(2))
            const label = findChild(root.editor, "blueprintReferenceHintLabel")
            verify(label !== null)
            compare(label.text, "2 blueprint reference(s)")
        }

        function test_R12_aReferenceOnTheFirstLineGetsNoHintOrGap() {
            doc.blueprintData = {
                count: 2,
                functionCount: 2,
                name: "open",
                functions: [{ line: 1, count: 1, name: "open" }, { line: 2, count: 1, name: "open" }],
                places: [],
                more: 0
            }
            root.editor.refreshBlueprintReferences()
            wait(10)
            compare(root.editor.blueprintFunctions.length, 1)
            compare(Number(doc.lineGaps["0"] ?? 0), 0)
            verify(Number(doc.lineGaps["1"] ?? 0) > 0)
            verify(findChild(root.editor, "blueprintReferenceHint") !== null)
        }

        function test_R12_clickingAReferenceHintAsksForThatFunction() {
            tryVerify(() => Number(doc.lineGaps["1"] ?? 0) > 0)
            const hint = findChild(root.editor, "blueprintReferenceHint")
            verify(hint !== null)
            waitForItemPolished(hint)
            const spy = Qt.createQmlObject("import QtTest; SignalSpy {}", root) as SignalSpy
            spy.target = root.editor
            spy.signalName = "functionReferencesRequested"
            mouseClick(hint, hint.width / 2, hint.height / 2)
            tryCompare(spy, "count", 1)
            const entry = spy.signalArguments[0][0]
            compare(entry.name, "open")
            compare(entry.count, 2)
            spy.destroy()
        }

        function test_R12_aFilesChangedSignalRefreshesTheHints() {
            tryVerify(() => Number(doc.lineGaps["1"] ?? 0) > 0)
            doc.blueprintData = {
                count: 1,
                functionCount: 1,
                name: "close",
                functions: [{ line: 3, count: 1, name: "close" }],
                places: [],
                more: 0
            }
            benchStub.filesChanged()
            tryVerify(() => Number(doc.lineGaps["2"] ?? 0) > 0)
            compare(Number(doc.lineGaps["1"] ?? 0), 0)
            const hint = findChild(root.editor, "blueprintReferenceHint")
            verify(hint !== null)
            compare(hint.y + hint.height, findChild(root.editor, "code").y + root.editor.lineTop(3))
        }

        function childrenNamed(item, name) {
            const found = []
            const stack = [item]
            while (stack.length > 0) {
                const next = stack.pop()
                if (next.objectName === name)
                    found.push(next)
                for (const child of next.children)
                    stack.push(child)
            }
            return found
        }

        function test_R12_lineNumbersSitOnTheCodeBaseline() {
            doc.blueprintData = { count: 0, functionCount: 0, name: "", functions: [], places: [], more: 0 }
            root.editor.refreshBlueprintReferences()
            wait(10)
            doc.lineGaps = ({ "1": 8 })

            const code = findChild(root.editor, "code")
            verify(code !== null)
            tryVerify(() => root.editor.lineGeometry.length === 3)
            tryVerify(() => root.editor.lineGroups().length === 2)

            const groups = root.editor.lineGroups()
            tryVerify(() => childrenNamed(root.editor, "lineNumberGroup").length === groups.length)
            const numbers = childrenNamed(root.editor, "lineNumberGroup")
            compare(numbers.length, groups.length)
            numbers.sort((left, right) => left.y - right.y)
            let line = 1
            for (let index = 0; index < groups.length; ++index) {
                const group = groups[index]
                const number = numbers[index]
                verify(number !== null)
                compare(number.text, group.text)
                fuzzyCompare(number.y + number.baselineOffset,
                             code.y + root.editor.lineBaseline(line), 0.01)
                for (let offset = 1; offset < group.lines; ++offset) {
                    fuzzyCompare(number.y + number.baselineOffset + offset * number.lineHeight,
                                 code.y + root.editor.lineBaseline(line + offset), 0.01)
                }
                line += group.lines
            }

            code.text = doc.body
            code.forceActiveFocus()
            code.cursorPosition = doc.positionOf(3, 1)
            tryVerify(() => code.activeFocus)
            const current = findChild(root.editor, "currentLineNumber")
            verify(current !== null)
            verify(current.visible)
            tryCompare(current, "text", "3")
            fuzzyCompare(current.y + current.baselineOffset,
                         code.y + root.editor.lineBaseline(3), 0.01)
        }

        function test_R12_thePanelListsTheFunctionsReferences() {
            const panel = root.panelComponent.createObject(root, { width: root.width, height: root.height,
                                                                  bench: benchStub })
            panel.blueprintMode = true
            panel.functionReferences = {
                name: "open",
                count: 5,
                rows: [
                    { file: "logic.gs", page: "g1", pageTitle: "Events", node: "n2", name: "open" },
                    { file: "logic.gs", page: "g2", pageTitle: "Ticks", node: "n9", name: "open" }
                ]
            }
            panel.show(2)
            const view = findChild(panel, "references")
            tryCompare(view, "count", 2)
            tryVerify(() => findChild(view.contentItem, "referenceRow") !== null)
            const row = findChild(view.contentItem, "referenceRow")
            compare(row.text, "Events · open")
            compare(row.detail, "logic.gs")
            const more = findChild(panel, "referencesMore")
            verify(more.visible)
            tryCompare(view.footerItem, "height", more.implicitHeight)
            compare(more.text, "and 3 more")
            const spy = Qt.createQmlObject("import QtTest; SignalSpy {}", root) as SignalSpy
            spy.target = panel
            spy.signalName = "blueprintReferenceChosen"
            waitForItemPolished(row)
            mouseClick(row, row.width / 2, row.height / 2)
            tryCompare(spy, "count", 1)
            compare(spy.signalArguments[0][0], "logic.gs")
            compare(spy.signalArguments[0][1], "g1")
            compare(spy.signalArguments[0][2], "n2")
            spy.destroy()
            panel.destroy()
        }

        function test_R12_thePanelSaysWhenAFunctionHasNoReferences() {
            const panel = root.panelComponent.createObject(root, { width: root.width, height: root.height,
                                                                  bench: benchStub })
            panel.blueprintMode = true
            panel.functionReferences = { name: "open", count: 0, rows: [] }
            panel.show(2)
            const empty = findChild(panel, "referencesEmpty")
            verify(empty.visible)
            compare(empty.text, "No references to open")
            panel.destroy()
        }
    }
}
