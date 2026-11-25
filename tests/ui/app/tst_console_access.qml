import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 600
    height: 400

    property var panel: null

    ScriptWorkbench {
        id: bench
    }

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ScriptWorkbenchPanel.qml"))
        panel = component.createObject(root, { width: root.width, height: root.height, bench: bench })
    }

    TestCase {
        name: "ScriptWorkbenchConsole"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            verify(root.panel !== null)
            bench.cancelChecks = 0
            bench.checking = false
            bench.checkNotice = ""
            bench.problems = []
            root.panel.showConsole()
            bench.consoleLines.clear()
            bench.consoleLines.append({ time: "17:52:34.608", text: "hello Ada", level: "info", file: "library.ts",
                                   line: 13, place: "library.ts:13", detail: "" })
            bench.consoleLines.append({ time: "17:52:34.700", text: "5", level: "warning", file: "", line: 0, place: "",
                                   detail: "" })
        }

        function test_R10_eachConsoleLineIsAReadableListItem() {
            const view = findChild(root.panel, "console")
            tryCompare(view, "count", 2)
            tryVerify(() => findChild(view.contentItem, "consoleLine") !== null)
            const line = findChild(view.contentItem, "consoleLine")
            verify(line !== null)
            compare(line.Accessible.role, Accessible.ListItem)
            compare(line.Accessible.name, "hello Ada")
            verify(line.Accessible.description.indexOf("17:52:34.608") >= 0)
            verify(line.Accessible.description.indexOf("library.ts:13") >= 0)
        }

        function test_R10_theConsoleIsAList() {
            const view = findChild(root.panel, "console")
            compare(view.Accessible.role, Accessible.List)
            compare(view.Accessible.name, "Console")
        }

        function test_R11_theStopButtonAppearsOnlyWhileACheckRunsAndCancelsIt() {
            root.panel.showConsole()
            tryCompare(findChild(root.panel, "stopCheck"), "visible", false)
            bench.checking = true
            root.panel.showProblems()
            const stop = findChild(root.panel, "stopCheck")
            tryCompare(findChild(root.panel, "checking"), "visible", true)
            tryCompare(stop, "visible", true)
            waitForItemPolished(stop.parent)
            mouseClick(stop, stop.width / 2, stop.height / 2)
            compare(bench.cancelChecks, 1)
            bench.checking = false
            tryCompare(stop, "visible", false)
            root.panel.showConsole()
        }

        function test_R10_aBlueprintProblemRowShowsTheBlockAndThePageWithoutInternalIds() {
            root.panel.blueprintMode = true
            root.panel.blueprintProblems = [{
                severity: "error", code: "bp.requiredPin", page: "g1", pageTitle: "Events", node: "n2",
                pin: "text", title: "Print Text", detail: "bp.requiredPin · g1 · n2 · text",
                text: "“Text” needs a value or a wire"
            }]
            root.panel.showProblems()
            const view = findChild(root.panel, "problems")
            tryCompare(view, "count", 1)
            tryVerify(() => findChild(view.contentItem, "problemLabel") !== null)
            const label = findChild(view.contentItem, "problemLabel")
            const where = findChild(view.contentItem, "problemWhere")
            verify(label !== null)
            verify(where !== null)
            compare(label.text, "“Text” needs a value or a wire")
            compare(where.text, "Print Text · Events")
            verify(label.text.indexOf("diag:") < 0)
            verify(label.text.indexOf("n2") < 0)
            verify(where.text.indexOf("bp.requiredPin") < 0)
            verify(where.text.indexOf("g1") < 0)
            const row = findChild(view.contentItem, "problemRow")
            compare(row.Accessible.description, "bp.requiredPin · g1 · n2 · text")
            root.panel.blueprintProblems = []
            root.panel.blueprintMode = false
            root.panel.showConsole()
        }

        function test_R12_aScriptProblemRowShowsTheChineseSummaryAndKeepsTheEnglishInTheDetails() {
            bench.problems = [{
                file: "logic.ts", inside: true, line: 4, column: 9, severity: "error", code: "GS-API-011",
                message: "脚本的参数类型不对", detail: "TypeError: GS-API-011 the text must be a string",
                source: "run", graph: "", node: "", pin: "", title: "", pageTitle: "", place: "logic.ts:4"
            }]
            root.panel.showProblems()
            const view = findChild(root.panel, "problems")
            tryCompare(view, "count", 1)
            tryVerify(() => findChild(view.contentItem, "problemLabel") !== null)
            const label = findChild(view.contentItem, "problemLabel")
            compare(label.text, "脚本的参数类型不对")
            const row = findChild(view.contentItem, "problemRow")
            verify(row.Accessible.description.indexOf("the text must be a string") >= 0)
            verify(row.Accessible.description.indexOf("GS-API-011") >= 0)
            bench.problems = []
            root.panel.showConsole()
        }

        function test_R12_aConsoleLineWhoseTextIsAChineseSummaryKeepsTheEnglishAsItsDetail() {
            bench.consoleLines.append({ time: "17:52:35.000", text: "脚本的参数类型不对", level: "error",
                                   file: "logic.ts", line: 4, place: "logic.ts:4",
                                   detail: "TypeError: GS-API-011 the text must be a string" })
            const view = findChild(root.panel, "console")
            tryCompare(view, "count", 3)
            const line = findChild(view.contentItem, "consoleLine")
            verify(line !== null)
            verify(line.Accessible.description.indexOf("the text must be a string") >= 0)
        }
    }
}
