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
