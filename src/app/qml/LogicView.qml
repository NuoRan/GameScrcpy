pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.Blueprint
import GameScrcpy.App

Item {
    id: view

    required property ScriptWorkbench bench
    property int tourBaseNodes: 0
    property int tourBaseWires: 0
    readonly property int tourNodes: (blueprintModel.graph.nodes ?? []).length
    readonly property int tourWires: (blueprintModel.graph.wires ?? []).length
    property ProfileEditor preview: null
    property var debugPause: null
    property var pendingJump: null
    property bool focusWaiting: false
    property int closing: -1
    property bool finding: false
    property string timelineKey: ""
    readonly property string selectionText: {
        if (view.blueprint) {
            const details = blueprintModel.details ?? {}
            return [details.title ?? "", details.subtitle ?? ""].filter(part => part !== "").join(" — ")
        }
        return view.currentEditor !== null ? view.currentEditor.document.path : ""
    }
    readonly property ScriptWorkbenchEditor currentEditor: editors.count > 0 && view.bench.current >= 0
                                                           ? editors.itemAt(view.bench.current) as ScriptWorkbenchEditor
                                                           : null
    readonly property ScriptDocument blueprintDocument: {
        if (view.currentEditor === null)
            return null
        const document = view.currentEditor.document
        return document.script || document.path.endsWith(".gsbp") ? document : null
    }
    readonly property bool blueprint: view.blueprintDocument !== null && view.blueprintDocument.path.endsWith(".gsbp")
    readonly property bool canUndo: view.blueprint ? blueprintModel.canUndo
                                                   : view.currentEditor !== null && view.currentEditor.canUndo
    readonly property bool canRedo: view.blueprint ? blueprintModel.canRedo
                                                   : view.currentEditor !== null && view.currentEditor.canRedo
    readonly property DebugRecord record: view.bench.debugRecord
    readonly property var timelineData: view.record.timeline
    readonly property var momentData: view.record.moment
    readonly property bool recordShown: view.record.active && view.blueprint && view.blueprintDocument !== null
    readonly property bool lookingBack: view.recordShown && (!view.record.live || view.debugPause !== null)
    readonly property var missingBlocks: {
        if (!view.blueprint)
            return []
        return (blueprintModel.graph.nodes ?? []).filter(node => (node.fix ?? "") === "missing")
    }
    readonly property int breakpointCount: {
        if (!view.blueprint)
            return 0
        return (blueprintModel.breakpointRows ?? []).filter(row => row.enabled === true).length
    }
    readonly property var migrationNotice: view.bench.migration ?? ({})
    readonly property bool migrationShown: view.blueprint && (view.migrationNotice.notice === true
                                                              || view.migrationProblem !== "")
    property string migrationProblem: String(view.migrationNotice.problem ?? "")
    property string migrationDetail: String(view.migrationNotice.problemDetail ?? "")

    onMigrationNoticeChanged: {
        view.migrationProblem = String(view.migrationNotice.problem ?? "")
        view.migrationDetail = String(view.migrationNotice.problemDetail ?? "")
    }
    readonly property string currentKeyControl: {
        const document = view.blueprintDocument
        return document !== null ? String(document.keyControl ?? "") : ""
    }
    property string keymapControl: ""
    readonly property int checkErrorCount: (view.bench.problems ?? []).filter(row => (row.severity ?? "") === "error").length
    readonly property int checkWarningCount: (view.bench.problems ?? []).filter(row => (row.severity ?? "") === "warning").length
    readonly property var codeColors: ({
        keyword: Theme.colors.accentText,
        string: Theme.colors.successText,
        number: Theme.colors.warningText,
        comment: Theme.colors.textTertiary,
        type: Theme.colors.infoText
    })

    function editorAt(index: int): ScriptWorkbenchEditor {
        return editors.itemAt(index) as ScriptWorkbenchEditor
    }

    function focusCurrent() {
        if (view.blueprint || !view.visible)
            return
        const editor = view.editorAt(view.bench.current)
        if (editor === null) {
            view.focusWaiting = true
            return
        }
        if (!editor.visible || editor.width <= 0) {
            view.focusWaiting = true
            return
        }
        view.focusWaiting = false
        editor.focusText()
    }

    function focusWantedOn(item: Item) {
        if (!view.focusWaiting || item === null)
            return
        view.focusCurrent()
    }

    function jump(path: string, line: int, column: int) {
        const index = view.bench.open(path)
        if (index < 0) {
            view.report(qsTr("%1 is not in this profile").arg(path))
            return
        }
        view.applyJump(index, line, column)
    }

    function jumpRecorded(path: string, line: int, column: int) {
        const index = view.bench.openRecorded(path)
        if (index < 0) {
            view.report(qsTr("%1 is not in this recording").arg(path))
            return
        }
        view.applyJump(index, line, column)
    }

    function applyJump(index: int, line: int, column: int) {
        const editor = view.editorAt(index)
        if (editor !== null) {
            editor.jumpTo(line, column)
            return
        }
        view.pendingJump = { index: index, line: line, column: column }
    }

    function settleJump() {
        const jump = view.pendingJump
        if (jump === null)
            return
        const editor = view.editorAt(jump.index)
        if (editor === null)
            return
        view.pendingJump = null
        editor.jumpTo(jump.line, jump.column)
    }

    function reference(id: string) {
        const index = view.bench.openControlBlueprint(id)
        if (index >= 0)
            view.bench.current = index
    }

    function openControlFile(control: string) {
        if (control === "")
            return
        const index = view.bench.openKeyFile(control)
        if (index >= 0)
            view.bench.current = index
    }

    function currentControl(): string {
        const document = view.blueprintDocument
        return document !== null ? String(document.keyControl ?? "") : ""
    }

    function restoreDefault(file: string) {
        if (file === "")
            return
        if (view.blueprintDocument === null || view.blueprintDocument.path !== file) {
            const opened = view.bench.open(file)
            if (opened < 0)
                return
            view.bench.current = opened
        }
        if (!view.bench.restoreKeyDefault(file))
            view.report(qsTr("This file has no default logic to go back to"))
    }

    function closeTab(index: int) {
        const editor = view.editorAt(index)
        if (editor !== null && editor.document.dirty) {
            view.closing = index
            unsaved.open()
            return
        }
        view.bench.closeDocument(index)
    }

    function documentName(index: int): string {
        const editor = view.editorAt(index)
        return editor !== null ? editor.document.name : ""
    }

    function cycleDocument(by: int) {
        const count = view.bench.count
        if (count < 2)
            return
        view.bench.current = (view.bench.current + by + count) % count
    }

    function undo() {
        if (view.blueprint)
            blueprintModel.undo()
        else if (view.currentEditor !== null)
            view.currentEditor.undo()
    }

    function redo() {
        if (view.blueprint)
            blueprintModel.redo()
        else if (view.currentEditor !== null)
            view.currentEditor.redo()
    }

    function report(problem: string) {
        if (problem === "")
            return
        if (view.blueprint)
            blueprintCanvas.showToast(problem)
        else
            toast.show(problem, "warn")
    }

    function placed(result: var) {
        if (result.problem !== "") {
            view.report(result.problem)
        } else if (result.key !== "") {
            const made = (blueprintModel.graph.nodes ?? []).some(node => node.key === result.key)
            if (made)
                blueprintModel.selection = [result.key]
            Qt.callLater(() => {
                if (blueprintCanvas !== null)
                    blueprintCanvas.keepInView(result.key)
            })
        }
    }

    function openNode(node: string) {
        const found = (blueprintModel.graph.nodes ?? []).find(item => item.key === node)
        if (found !== undefined && (found.type ?? "") === "flow.timeline") {
            view.openTimeline(node)
            return
        }
        view.openDefinition(node)
    }

    function openDefinition(node: string) {
        const found = blueprintModel.definition(node) ?? ({})
        const kind = String(found.kind ?? "")
        if (kind === "")
            return
        if (kind === "page") {
            const page = String(found.page ?? "")
            if (page !== "" && blueprintModel.page !== page)
                blueprintModel.page = page
            return
        }
        if (kind === "file") {
            view.openReference(String(found.file ?? ""), String(found.page ?? ""), String(found.node ?? ""))
            return
        }
        if (kind === "code") {
            view.jumpSymbol(String(found.file ?? ""), String(found.symbol ?? ""))
            return
        }
        if (kind === "node") {
            const key = String(found.node ?? "")
            if (key !== "")
                blueprintModel.focusNode(key)
            return
        }
        if (kind === "variable") {
            view.selectMember("vars", String(found.node ?? ""))
            const key = String(found.symbol ?? "")
            if (key !== "")
                blueprintModel.editVariable(key)
            return
        }
        if (kind === "dispatcher") {
            view.selectMember("dispatchers", "dispatcher:" + String(found.symbol ?? ""))
            return
        }
        if (kind === "control") {
            const file = String(found.file ?? "")
            if (file === "")
                return
            const index = view.bench.open(file)
            if (index >= 0) {
                view.bench.current = index
                return
            }
            view.reference(String(found.symbol ?? ""))
            return
        }
        if (kind === "help")
            Commands.trigger("app.help", view.helpTopic(String(found.topic ?? "")))
    }

    function helpTopic(name: string): string {
        const dot = name.indexOf(".")
        if (dot > 0) {
            const page = "api/" + name.substring(0, dot)
            if (HelpLibrary.contains(page))
                return page
        }
        return "api"
    }

    function selectMember(section: string, key: string) {
        if (key === "")
            return
        blueprintSidebar.currentItem = { section: section, item: key, member: "" }
    }

    function jumpSymbol(path: string, symbol: string) {
        if (path === "")
            return
        view.bench.openSymbol(path, symbol)
    }

    function openParent() {
        const parent = blueprintModel.parentClass ?? ({})
        const kind = String(parent.kind ?? "")
        if (kind === "component") {
            const problem = DeviceManager.openComponent(String(parent.ref ?? ""))
            if (problem !== "")
                view.report(problem)
        } else if (kind === "help") {
            const topic = String(parent.topic ?? "keymap-editor")
            Commands.trigger("app.help", HelpLibrary.contains(topic) ? topic : "keymap-editor")
        }
    }

    function focusReference(page: string, node: string) {
        if (node !== "") {
            blueprintModel.focusNode(node)
            return
        }
        if (page !== "" && blueprintModel.page !== page)
            blueprintModel.page = page
    }

    function openReference(file: string, page: string, node: string) {
        const current = view.blueprintDocument
        if (file !== "" && (current === null || file !== current.path)) {
            const index = view.bench.open(file)
            if (index < 0) {
                view.report(qsTr("%1 is not in this profile").arg(file))
                return
            }
            view.bench.current = index
        }
        view.focusReference(page, node)
    }

    function findReferences(what: string, profile: bool) {
        if (what === "" || !view.blueprint)
            return
        blueprintModel.findReferences(what, profile)
    }

    function openReferencesTab() {
        if (!view.blueprint)
            return
        consolePanel.showConsole()
        const item = blueprintSidebar.currentItem
        const what = item !== null ? view.referenceWhat(String(item.section ?? ""), String(item.item ?? "")) : ""
        if (what !== "")
            view.findReferences(what, false)
        else
            blueprintModel.showReferences()
    }

    function openProfileFind() {
        if (!view.blueprint)
            return
        blueprintModel.findInProfile("")
        blueprintReferences.focusSearch()
    }

    function referenceWhat(section: string, key: string): string {
        if (key.startsWith("variable:") || key.startsWith("local:"))
            return "var:" + key.substring(key.indexOf(":") + 1)
        if (key.startsWith("var:"))
            return "var:" + key.substring(4)
        if (key.startsWith("event:")) {
            const targets = blueprintModel.referenceTargets(key.substring(6))
            return targets.length > 0 ? String(targets[0]) : ""
        }
        if (section === "functions")
            return "function:" + key
        if (key.startsWith("dispatcher:") || key.startsWith("control:"))
            return key
        if (key.startsWith("def:"))
            return (section === "enums" ? "enum:" : "struct:") + key.substring(4)
        if (key.startsWith("codeDef:"))
            return key.substring(8)
        return ""
    }

    function graphKindOf(key: string): string {
        for (const section of blueprintModel.sidebar ?? []) {
            if (String(section.key ?? "") !== "graphs")
                continue
            for (const item of section.items ?? []) {
                if (String(item.key ?? "") === key)
                    return String(item.kind ?? "")
            }
        }
        return ""
    }

    function memberKeyOf(section: string, key: string): string {
        if (section === "functions" && key.indexOf(":") < 0)
            return "fn:" + key
        if (section === "graphs" && view.graphKindOf(key) === "events")
            return "graph:" + key
        return key
    }

    function fillMenu(menu: var, actions: var) {
        while (menu.count > 0) {
            const old = menu.takeItem(0)
            if (old)
                old.destroy()
        }
        for (const action of actions) {
            if (action.separator === true) {
                menu.addItem(menuSeparatorMaker.createObject(null))
                continue
            }
            const made = menuItemMaker.createObject(null, {
                objectName: action.name ?? "",
                text: action.text,
                iconName: action.icon ?? "",
                shortcut: action.shortcut ?? "",
                danger: action.danger === true,
                enabled: action.enabled !== false
            })
            if (typeof action.run === "function")
                made.triggered.connect(action.run)
            menu.addItem(made)
        }
    }

    function isMember(key: string): bool {
        return ["variable:", "local:", "event:", "fn:", "macro:", "def:", "dispatcher:", "graph:"].some(
                    lead => key.startsWith(lead))
    }

    function canRename(item: var): bool {
        const key = String(item.item ?? "")
        return key.startsWith("bookmark:") || view.isMember(view.memberKeyOf(String(item.section ?? ""), key))
    }

    function renameItem(item: var, name: string) {
        const key = String(item.item ?? "")
        if (key.startsWith("bookmark:")) {
            view.report(blueprintModel.renameBookmark(key.substring(9), name))
            return
        }
        const member = view.memberKeyOf(String(item.section ?? ""), key)
        if (view.isMember(member))
            view.report(blueprintModel.renameMember(member, name))
    }

    function sidebarActions(item: var): var {
        const section = String(item.section ?? "")
        const key = String(item.item ?? "")
        if (key.startsWith("bookmark:")) {
            const id = key.substring(9)
            return [
                { name: "bpMenuJumpBookmark", text: qsTr("Go to the bookmark"), icon: "navigation",
                  run: () => blueprintModel.jumpBookmarkId(id) },
                { name: "bpMenuRenameBookmark", text: qsTr("Rename"), icon: "type", shortcut: "F2",
                  run: () => sidebarMenu.renameAfter = item },
                { separator: true },
                { name: "bpMenuDeleteBookmark", text: qsTr("Delete"), icon: "trash-2", shortcut: "Del", danger: true,
                  run: () => blueprintModel.deleteBookmark(id) }
            ]
        }
        const list = []
        const member = view.memberKeyOf(section, key)
        if (view.isMember(member)) {
            const graph = member.startsWith("fn:") || member.startsWith("macro:") || member.startsWith("graph:")
            const event = member.startsWith("event:")
            list.push({ name: "bpMenuEditMember", text: graph ? qsTr("Open") : event ? qsTr("Go to") : qsTr("Edit…"),
                        icon: graph ? "workflow" : event ? "navigation" : "pencil",
                        run: () => blueprintSidebar.activate({ item: key, section: section }) })
            list.push({ name: "bpMenuRenameMember", text: qsTr("Rename"), icon: "type", shortcut: "F2",
                        run: () => sidebarMenu.renameAfter = item })
            list.push({ name: "bpMenuDeleteMember", text: qsTr("Delete"), icon: "trash-2", shortcut: "Del", danger: true,
                        run: () => view.report(blueprintModel.deleteMember(member)) })
        } else if (section === "graphs") {
            list.push({ name: "bpMenuEditMember", text: qsTr("Open"), icon: "workflow",
                        run: () => blueprintSidebar.activate({ item: key, section: section }) })
        }
        const what = view.referenceWhat(section, key)
        if (what !== "") {
            if (list.length > 0)
                list.push({ separator: true })
            list.push({ name: "bpMenuFindReferencesItem", text: qsTr("Find references"), icon: "search",
                        run: () => view.findReferences(what, false) })
            list.push({ name: "bpMenuFindReferencesProfile", text: qsTr("Find references in all blueprints"),
                        icon: "layers", run: () => view.findReferences(what, true) })
        }
        if (key.startsWith("interface:")) {
            if (list.length > 0)
                list.push({ separator: true })
            list.push({ name: "bpMenuRemoveInterface", text: qsTr("Stop implementing the interface"), icon: "unlink",
                        danger: true, run: () => view.report(blueprintModel.removeInterface(key.substring(10))) })
        }
        return list
    }

    function showItemMenu(item: var, at: point) {
        const actions = view.sidebarActions(item)
        if (actions.length === 0)
            return
        blueprintSidebar.currentItem = item
        view.fillMenu(sidebarMenu, actions)
        sidebarMenu.popup(at.x, at.y)
    }

    function bookmarkId(key: string): string {
        return key.startsWith("bookmark:") ? key.substring(9) : ""
    }

    function addBookmark() {
        const problem = blueprintModel.addBookmark("")
        if (problem !== "") {
            view.report(problem)
            return
        }
        Qt.callLater(() => {
            const section = (blueprintModel.sidebar ?? []).find(entry => String(entry.key ?? "") === "bookmarks")
            const items = section !== undefined ? (section.items ?? []) : []
            if (items.length === 0)
                return
            const last = items[items.length - 1]
            blueprintSidebar.startRename({ section: "bookmarks", item: String(last.key ?? ""), member: "",
                                           title: String(last.title ?? "") })
        })
    }

    function setBookmark(number: int) {
        const state = blueprintCanvas.currentView ?? ({})
        blueprintModel.setBookmarkAt(number, Number(state.x ?? 0), Number(state.y ?? 0),
                                     Number(state.zoom ?? 1))
    }

    function openTimeline(node: string) {
        view.timelineKey = node
        timelineSheet.open()
    }

    function runDetailAction(name: string) {
        if (name !== "editTimeline" || !view.blueprint)
            return
        if (blueprintModel.selection.length !== 1)
            return
        view.openTimeline(blueprintModel.selection[0])
    }

    function goToNode(node: string) {
        blueprintModel.focusNode(node)
        blueprintCanvas.forceActiveFocus(Qt.OtherFocusReason)
    }

    function openFind() {
        view.finding = true
        findBar.open()
    }

    function closeFind() {
        view.finding = false
        blueprintCanvas.forceActiveFocus(Qt.OtherFocusReason)
    }

    function showResults() {
        const rows = []
        for (const entry of blueprintModel.results ?? [])
            rows.push(entry)
        for (const entry of view.bench.problems ?? []) {
            if (String(entry.source ?? "") === "blueprint")
                continue
            const place = String(entry.file ?? "")
            rows.push({ severity: String(entry.severity ?? ""),
                        code: String(entry.code ?? ""),
                        text: String(entry.message ?? ""),
                        title: Number(entry.line ?? 0) > 0 ? place + ":" + Number(entry.line) : place,
                        pageTitle: "", node: "", page: "", pin: "" })
        }
        compileResults.results = rows
        const at = compileChip.mapToItem(view, 0, compileChip.height)
        compileResults.x = Math.max(Theme.space.sm, Math.min(view.width - compileResults.width - Theme.space.sm,
                                                             at.x + compileChip.width - compileResults.width))
        compileResults.y = at.y + Theme.space.xs
        compileResults.open()
    }

    function makeNew(kind: string) {
        if (kind === "interface") {
            interfaceDialog.open()
            return
        }
        if (kind === "codeLibrary") {
            const library = view.bench.newCode("library")
            if (library >= 0)
                view.bench.current = library
            return
        }
        const index = kind === "code" ? view.bench.newCode("profile") : view.bench.newBlueprint(kind)
        if (index >= 0)
            view.bench.current = index
    }

    function chooseInterface() {
        const free = blueprintModel.interfaces().filter(entry => entry.implemented !== true)
        const actions = free.map(entry => ({
            name: "bpImplement_" + entry.name,
            text: String(entry.name),
            icon: "layers",
            shortcut: qsTr("%n function(s)", "", Number(entry.functions ?? 0)),
            run: () => view.report(blueprintModel.addInterface(String(entry.name)))
        }))
        if (actions.length === 0)
            actions.push({ name: "bpImplementNone", text: qsTr("Every blueprint interface is already implemented"),
                           enabled: false })
        actions.push({ separator: true })
        actions.push({ name: "bpNewInterfaceItem", text: qsTr("New blueprint interface…"), icon: "plus",
                       run: () => interfaceDialog.open() })
        view.fillMenu(interfaceMenu, actions)
        interfaceMenu.popup()
    }

    function sendBreakpoints() {
        if (!view.bench.debugging || view.blueprintDocument === null)
            return
        const file = view.blueprintDocument.path
        view.bench.setBreakpoints(blueprintModel.breakpointPositions().filter(point => point.enabled)
                                  .map(point => file + "#" + point.position))
    }

    function step(mode: int) {
        if (view.debugPause !== null)
            view.bench.resume(view.debugPause.pause, mode)
    }

    function replay(file: string, position: string, values: var) {
        if (view.record.opened) {
            const index = view.bench.openRecorded(file)
            if (index >= 0)
                view.bench.current = index
        }
        if (view.blueprintDocument !== null && view.blueprintDocument.path === file) {
            blueprintModel.pausedAt(position, values)
            if (file.toLowerCase().endsWith(".gsbp"))
                blueprintModel.focusNode(String(position ?? ""))
        } else {
            blueprintModel.resumed()
        }
    }

    function debugTitle(pause: var): string {
        if (pause === null)
            return ""
        const file = String(pause.file ?? "")
        const node = String(pause.position ?? "")
        if (!file.toLowerCase().endsWith(".gsbp"))
            return qsTr("%1, line %2").arg(file).arg(node.split(":")[0])
        const found = (blueprintModel.graph.nodes ?? []).find(item => item.key === node)
        return qsTr("%1 · %2").arg(file).arg(found !== undefined ? (found.title ?? node) : node)
    }

    function chooseStack(index: int) {
        const entry = (view.momentData.stack ?? [])[index]
        if (entry === undefined)
            return
        const place = String(entry.place ?? "")
        const hash = place.lastIndexOf("#")
        if (hash > 0) {
            const file = place.substring(0, hash)
            const node = place.substring(hash + 1)
            if (view.record.opened) {
                view.jumpRecorded(file, 1, 1)
                return
            }
            const target = view.blueprintDocument !== null && view.blueprintDocument.path === file
                           ? view.bench.current : view.bench.open(file)
            if (target >= 0)
                view.bench.current = target
            blueprintModel.focusNode(node)
            return
        }
        const split = place.lastIndexOf(":")
        if (split <= 0)
            return
        if (view.record.opened)
            view.jumpRecorded(place.substring(0, split), Number(place.substring(split + 1)), 1)
        else
            view.jump(place.substring(0, split), Number(place.substring(split + 1)), 1)
    }

    function pick(node: string, pin: string, kind: string) {
        const found = (blueprintModel.graph.nodes ?? []).find(item => item.key === node)
        const input = found !== undefined ? (found.inputs ?? []).find(item => item.name === pin) : undefined
        const where = qsTr("%1 · %2").arg(found?.title ?? "").arg(input?.label ?? pin)
        const prompt = kind === "point" ? qsTr("Click the picture to fill in %1").arg(where)
                     : kind === "region" ? qsTr("Drag a box on the picture to fill in %1").arg(where)
                                         : qsTr("Drag a box around the picture to find, to fill in %1").arg(where)
        view.bench.pickOnPicture(node, pin, kind, prompt)
    }

    function activateItem(item: var) {
        const key = item.item ?? ""
        const section = item.section ?? ""
        if (section === "interfaces") {
            if ((item.member ?? "") !== "")
                blueprintModel.page = String(item.member)
            return
        }
        if (key.startsWith("control:"))
            view.reference(key.substring(8))
        else if (key.startsWith("bookmark:"))
            blueprintModel.jumpBookmarkId(key.substring(9))
        else if (key.startsWith("fn:"))
            blueprintModel.page = key.substring(3)
        else if (key.startsWith("macro:"))
            blueprintModel.page = key.substring(6)
        else if (key.startsWith("lib:"))
            view.openLibrary("fn:" + key.substring(4))
        else if (key.startsWith("file:")) {
            const index = view.bench.open(key.substring(5))
            if (index >= 0)
                view.bench.current = index
        } else if (key.startsWith("event:"))
            blueprintModel.focusNode(key.substring(6))
        else if (key.startsWith("override:"))
            view.report(String(blueprintModel.add(String(item.place ?? ""), 0, 0, "", "").problem ?? ""))
        else if (key.startsWith("variable:") || key.startsWith("local:"))
            blueprintModel.editVariable(key.substring(key.indexOf(":") + 1))
        else if (section === "functions" || section === "graphs")
            blueprintModel.page = key
    }

    function openLibrary(page: string) {
        const index = view.bench.openLibrary()
        if (index < 0) {
            view.report(qsTr("This profile has no function library yet"))
            return
        }
        view.bench.current = index
        if (page !== "" && blueprintModel.page !== page)
            blueprintModel.page = page
    }

    function addTo(section: string) {
        if (section === "library")
            view.makeNew("library")
        else if (section === "bookmarks")
            view.addBookmark()
        else if (section === "interfaces")
            view.chooseInterface()
    }

    onCodeColorsChanged: view.bench.setColors(view.codeColors)
    onBlueprintDocumentChanged: view.finding = false
    onVisibleChanged: {
        if (view.visible)
            view.focusCurrent()
        else
            view.focusWaiting = false
    }

    Connections {
        target: view.bench

        function onNotify(message: string, tone: string) {
            toast.show(message, tone)
        }

        function onPicked(node: string, pin: string, kind: string, name: string) {
            view.report(blueprintModel.setValue(node, pin, name))
        }

        function onRevealRequested(path: string, line: int, column: int) {
            view.jump(path, line, column)
        }

        function onCurrentChanged() {
            view.focusCurrent()
        }

        function onMachineState(state: var) {
            blueprintModel.replayMachines([])
            if (view.blueprintDocument !== null && view.blueprintDocument.path === state.file)
                blueprintModel.machineState(String(state.node ?? "") !== "" ? String(state.node) : String(state.line),
                                            state.state, state.reason, state.since)
        }

        function onReplayMachines(states: var) {
            blueprintModel.replayMachines(states ?? [])
        }

        function onDebugChanged() {
            blueprintModel.debugging = view.bench.debugging || view.record.opened
            if (view.bench.debugging) {
                view.sendBreakpoints()
            } else {
                view.debugPause = null
                blueprintModel.resumed()
            }
        }

        function onDebugHits(hits: var) {
            if (view.blueprintDocument === null || !view.record.live)
                return
            const file = view.blueprintDocument.path
            for (const hit of hits) {
                if (hit.file === file)
                    blueprintModel.hit(hit.position)
            }
        }

        function onDebugPaused(pause: var) {
            view.debugPause = pause
            view.record.goLive()
            if (view.blueprintDocument === null || view.blueprintDocument.path !== pause.file) {
                const index = view.bench.open(pause.file)
                if (index >= 0)
                    view.bench.current = index
            }
            blueprintModel.pausedAt(pause.position, pause.values)
        }

        function onDebugResumed(pause: var) {
            if (view.debugPause === null || view.debugPause.pause !== pause)
                return
            view.debugPause = null
            if (view.record.live)
                blueprintModel.resumed()
        }
    }

    Connections {
        target: view.record

        function onReplayed(file: string, position: string, values: var) {
            view.replay(file, position, values)
        }

        function onWentLive() {
            if (view.debugPause !== null)
                view.replay(view.debugPause.file, view.debugPause.position, view.debugPause.values)
            else
                blueprintModel.resumed()
        }

        function onChanged() {
            blueprintModel.debugging = view.bench.debugging || view.record.opened
        }
    }

    Connections {
        target: blueprintModel

        function onGraphChanged() {
            view.sendBreakpoints()
        }

        function onFocusRequested(key: string) {
            blueprintCanvas.revealNode(key)
        }
    }

    Shortcut {
        sequence: "Ctrl+Tab"
        enabled: view.bench.count > 1
        onActivated: view.cycleDocument(1)
    }

    Shortcut {
        sequence: "Ctrl+Shift+Tab"
        enabled: view.bench.count > 1
        onActivated: view.cycleDocument(-1)
    }

    Shortcut {
        sequence: "Ctrl+1"
        enabled: view.blueprint
        onActivated: view.setBookmark(1)
    }

    Shortcut {
        sequence: "Ctrl+2"
        enabled: view.blueprint
        onActivated: view.setBookmark(2)
    }

    Shortcut {
        sequence: "Ctrl+3"
        enabled: view.blueprint
        onActivated: view.setBookmark(3)
    }

    Shortcut {
        sequence: "Ctrl+4"
        enabled: view.blueprint
        onActivated: view.setBookmark(4)
    }

    Shortcut {
        sequence: "Ctrl+5"
        enabled: view.blueprint
        onActivated: view.setBookmark(5)
    }

    Shortcut {
        sequence: "Ctrl+6"
        enabled: view.blueprint
        onActivated: view.setBookmark(6)
    }

    Shortcut {
        sequence: "Ctrl+7"
        enabled: view.blueprint
        onActivated: view.setBookmark(7)
    }

    Shortcut {
        sequence: "Ctrl+8"
        enabled: view.blueprint
        onActivated: view.setBookmark(8)
    }

    Shortcut {
        sequence: "Ctrl+9"
        enabled: view.blueprint
        onActivated: view.setBookmark(9)
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.colors.bgBase
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }

    Workbench {
        id: frame

        objectName: "logicFrame"
        anchors.fill: parent
        barShown: false
        leftOpen: true
        bottomOpen: true

        leftContent: [
            BlueprintFileTree {
                id: blueprintFileTree

                objectName: "blueprintFileTree"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: Math.round(parent.height * 0.45)
                visible: view.blueprint
                files: {
                    const files = view.bench.files
                    return files !== null && view.blueprint ? view.bench.folderFiles() : []
                }
                current: view.blueprintDocument !== null ? view.blueprintDocument.path : ""
                onFileChosen: file => {
                    const index = view.bench.open(file)
                    if (index >= 0)
                        view.bench.current = index
                }
                onRestoreRequested: file => view.restoreDefault(file)
                onLocateRequested: view.bench.locateKeyInKeymap()
            },
            ScriptWorkbenchTree {
                anchors.fill: parent
                visible: !view.blueprint
                bench: view.bench
                onOpened: path => view.bench.open(path)
            },
            BlueprintSidebar {
                id: blueprintSidebar

                objectName: "blueprintSidebar"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: blueprintFileTree.bottom
                anchors.bottom: parent.bottom
                anchors.topMargin: view.blueprint ? Theme.space.xs : 0
                visible: view.blueprint
                sections: blueprintModel.sidebar
                model: blueprintModel
                onItemActivated: item => view.activateItem(item)
                onItemContextRequested: (item, at) => view.showItemMenu(item, at)
                canRename: item => view.canRename(item)
                blueprintFiles: () => view.bench.newFileMenu().filter(entry => entry.kind === "blueprint"
                                                                              && entry.id !== "library")
                onBlueprintFileChosen: path => {
                    const index = view.bench.newBlueprintFile(path)
                    if (index >= 0)
                        view.bench.current = index
                }
                onRenameRequested: (item, name) => view.renameItem(item, name)
                onDeleteRequested: item => {
                    const key = String(item.item ?? "")
                    if (key.startsWith("bookmark:"))
                        blueprintModel.deleteBookmark(key.substring(9))
                    else
                        view.report(blueprintModel.deleteMember(view.memberKeyOf(String(item.section ?? ""), key)))
                }
                onAddClicked: section => view.addTo(section)
                onNewRequested: kind => view.makeNew(kind)
            }
        ]

        sidebarContent: [
            ScriptWorkbenchSidebar {
                id: scriptSidebar

                anchors.fill: parent
                visible: !blueprintDetails.shown && !view.lookingBack
                bench: view.bench
                breakpoints: view.breakpointCount
                onRecordOpened: {
                    view.record.seek(view.timelineData.playhead ?? 0)
                }
            },
            BlueprintDetails {
                id: blueprintDetails

                readonly property bool shown: view.blueprint && !blueprintDetails.empty && !view.lookingBack

                objectName: "blueprintDetails"
                anchors.fill: parent
                visible: blueprintDetails.shown
                details: blueprintModel.details
                onFieldEdited: (name, value) => {
                    blueprintDetails.problemField = ""
                    blueprintDetails.problemText = ""
                    const problem = blueprintModel.editDetail(name, value)
                    blueprintDetails.problemField = problem === "" ? "" : name
                    blueprintDetails.problemText = problem
                    view.report(problem)
                }
                onActionTriggered: name => view.runDetailAction(name)
            },
            Item {
                objectName: "logicMoment"
                anchors.fill: parent
                visible: view.lookingBack

                Item {
                    id: recordHead

                    objectName: "debugRecordHead"
                    width: parent.width
                    height: view.record.opened ? Theme.size.tab : 0
                    visible: view.record.opened

                    Icon {
                        id: recordIcon

                        x: Theme.space.lg
                        anchors.verticalCenter: parent.verticalCenter
                        name: "history"
                        size: Theme.size.iconSmall
                        color: Theme.colors.accentText
                    }

                    Text {
                        anchors.left: recordIcon.right
                        anchors.leftMargin: Theme.space.sm
                        anchors.right: closeRecord.left
                        anchors.rightMargin: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Debug record · %1").arg(view.record.name)
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.label.size
                        font.weight: Font.DemiBold
                    }

                    Button {
                        id: closeRecord

                        objectName: "closeDebugRecord"
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        small: true
                        tone: "ghost"
                        iconName: "x"
                        text: qsTr("Close")
                        onClicked: view.record.close()
                    }

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: Theme.size.stroke
                        color: Theme.colors.strokeSubtle
                    }
                }

                DebugMoment {
                    anchors.fill: parent
                    anchors.topMargin: recordHead.height
                    title: view.momentData.title ?? ""
                    subtitle: view.momentData.subtitle ?? ""
                    frame: view.momentData.frame ?? ""
                    boxes: view.momentData.boxes ?? []
                    result: view.momentData.result ?? ""
                    variables: view.momentData.variables ?? []
                    stack: view.momentData.stack ?? []
                    onStackChosen: index => view.chooseStack(index)
                }
            }
        ]

        bottomContent: [
            ScriptWorkbenchPanel {
                id: consolePanel

                anchors.fill: parent
                visible: !view.blueprint || blueprintModel.blueprintReferences.open !== true
                bench: view.bench
                blueprintMode: view.blueprint
                blueprintProblems: blueprintModel.results
                onJumped: (path, line, column) => view.jump(path, line, column)
                onBlueprintProblemChosen: (page, node) => {
                    if (node !== "") {
                        blueprintModel.focusNode(node)
                    } else if (page !== "") {
                        blueprintModel.page = page
                    }
                }
                onReferencesTabOpened: view.openReferencesTab()
            },
            BlueprintReferences {
                id: blueprintReferences

                objectName: "blueprintReferencesPanel"
                anchors.fill: parent
                visible: view.blueprint && blueprintModel.blueprintReferences.open === true
                references: blueprintModel.blueprintReferences
                onScopeChosen: whole => blueprintModel.setReferenceScope(whole)
                onRowChosen: (file, page, node) => view.openReference(file, page, node)
                onTextSearched: query => blueprintModel.findInProfile(query)
                onClosed: blueprintModel.closeReferences()
            }
        ]
    }

    Item {
        id: canvas

        objectName: "codeCanvas"
        x: frame.canvasRect.x
        y: frame.canvasRect.y
        width: frame.canvasRect.width
        height: frame.canvasRect.height
        clip: true

        Rectangle {
            id: tabStrip

            objectName: "documentTabs"
            width: parent.width
            height: fileTabs.height + (pagesStrip.visible ? pagesStrip.height : 0)
            color: Theme.colors.bgBase

            Flickable {
                id: fileTabs

                anchors.left: parent.left
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.rightMargin: view.blueprint ? compileChip.width + 2 * Theme.space.sm : Theme.space.sm
                height: Theme.size.tab
                clip: true
                contentWidth: tabRow.width
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.HorizontalFlick

                Row {
                    id: tabRow

                    height: parent.height

                    Repeater {
                        model: view.bench.documents

                        delegate: Rectangle {
                            id: tab

                            required property ScriptDocument document
                            required property int index
                            readonly property bool current: index === view.bench.current

                            objectName: "documentTab"
                            width: tabContent.implicitWidth + Theme.space.md + Theme.space.xs
                            height: tabRow.height
                            color: tab.current ? Theme.colors.bgRaised
                                               : tabHover.hovered ? Theme.colors.stateHover : "transparent"

                            HoverHandler {
                                id: tabHover
                            }

                            TapHandler {
                                onTapped: view.bench.current = tab.index
                            }

                            TapHandler {
                                acceptedButtons: Qt.MiddleButton
                                onTapped: view.closeTab(tab.index)
                            }

                            Row {
                                id: tabContent

                                x: Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.xs

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: tab.document.image ? "camera" : tab.document.recorded ? "history"
                                          : tab.document.path.endsWith(".gsbp") ? "workflow" : "code-xml"
                                    size: Theme.size.iconSmall
                                    color: tab.current ? Theme.colors.accentText : Theme.colors.textTertiary
                                }

                                Text {
                                    objectName: "unsavedMark"
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: tab.document.dirty
                                    textFormat: Text.PlainText
                                    text: "•"
                                    color: Theme.colors.accent
                                    font.pixelSize: Theme.type.label.size
                                    Accessible.role: Accessible.StaticText
                                    Accessible.name: qsTr("Not saved")
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: tab.document.name
                                    color: tab.current ? Theme.colors.textPrimary : Theme.colors.textSecondary
                                    font.pixelSize: Theme.type.label.size
                                }

                                Button {
                                    objectName: "closeTab"
                                    anchors.verticalCenter: parent.verticalCenter
                                    tone: "ghost"
                                    small: true
                                    iconName: "x"
                                    description: qsTr("Close %1").arg(tab.document.name)
                                    focusPolicy: Qt.NoFocus
                                    onClicked: view.closeTab(tab.index)
                                }
                            }

                            Rectangle {
                                anchors.bottom: parent.bottom
                                visible: tab.current
                                width: parent.width
                                height: Theme.size.tabIndicator
                                color: Theme.colors.accent
                            }
                        }
                    }
                }
            }

            BlueprintPages {
                id: pagesStrip

                objectName: "blueprintPages"
                anchors.left: parent.left
                anchors.top: fileTabs.bottom
                anchors.right: compileChip.left
                anchors.rightMargin: Theme.space.sm
                visible: view.blueprint && view.blueprintDocument !== null
                pages: blueprintModel.pages
                crumbs: blueprintModel.crumbs
                current: blueprintModel.page
                parentTitle: blueprintModel.parentClass.title ?? ""
                onPageChosen: key => blueprintModel.page = key
                onCrumbChosen: key => blueprintModel.page = key
                onParentChosen: view.openParent()
                onPageRenamed: (key, name) => view.report(blueprintModel.renameMember("graph:" + key, name))
                onPageDeleted: key => view.report(blueprintModel.deleteMember("graph:" + key))
            }

            BlueprintStatusChip {
                id: compileChip

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.sm
                y: (Theme.size.tab - height) / 2
                visible: view.blueprint && !blueprintModel.loading
                status: view.checkErrorCount > 0 ? "errors"
                        : (blueprintModel.errorCount > 0 ? "errors"
                           : (view.checkWarningCount + blueprintModel.warningCount > 0 ? "warnings" : "ok"))
                errorCount: blueprintModel.errorCount + view.checkErrorCount
                warningCount: blueprintModel.warningCount + view.checkWarningCount
                onClicked: view.showResults()
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Theme.size.stroke
                color: Theme.colors.strokeSubtle
            }
        }

        Item {
            id: editorArea

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: tabStrip.bottom
            anchors.bottom: parent.bottom
            visible: !view.blueprint || view.blueprintDocument === null

            Repeater {
                id: editors

                model: view.bench.documents

                delegate: ScriptWorkbenchEditor {
                    required property int index

                    anchors.fill: parent
                    visible: index === view.bench.current && !view.blueprint
                    Component.onCompleted: {
                        view.settleJump()
                        view.focusWantedOn(view.editorAt(index))
                    }
                    onVisibleChanged: {
                        view.settleJump()
                        view.focusWantedOn(view.editorAt(index))
                    }
                    onWidthChanged: view.focusWantedOn(view.editorAt(index))
                }

                onCountChanged: view.settleJump()
            }

            Column {
                objectName: "addLogic"
                anchors.centerIn: parent
                width: Math.min(parent.width - 2 * Theme.space.xxl, Theme.size.dialogWidth)
                visible: view.bench.count === 0 && !view.bench.hasLogic
                spacing: Theme.space.lg

                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: "workflow"
                    size: Theme.size.iconHero
                    color: Theme.colors.textTertiary
                }

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: qsTr("This profile has no logic yet")
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.subtitle.size
                    font.weight: Theme.type.subtitle.weight
                }

                Button {
                    objectName: "addLogicButton"
                    anchors.horizontalCenter: parent.horizontalCenter
                    tone: "primary"
                    iconName: "plus"
                    text: qsTr("New blueprint")
                    onClicked: view.makeNew("profile")
                }
            }

            Text {
                objectName: "chooseFile"
                anchors.centerIn: parent
                visible: view.bench.count === 0 && view.bench.hasLogic
                textFormat: Text.PlainText
                text: qsTr("Choose a file on the left")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.body.size
            }
        }

        BlueprintCanvas {
            id: blueprintCanvas

            objectName: "logicBlueprint"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: missingNotice.visible ? missingNotice.bottom + Theme.space.sm
                                              : migrationNotice.visible ? migrationNotice.bottom + Theme.space.sm
                                                                        : tabStrip.bottom
            anchors.bottom: timelineBar.top
            visible: view.blueprint && view.blueprintDocument !== null
            graph: blueprintModel.graph
            selection: blueprintModel.selection
            viewState: blueprintModel.viewState
            debugging: blueprintModel.debugging
            pausedNode: blueprintModel.pausedNode
            pinValues: blueprintModel.pinValues
            reached: blueprintModel.reached
            check: (from, fromPin, to, toPin) => blueprintModel.check(from, fromPin, to, toPin)
            catalog: (fromNode, fromPin, query) => blueprintModel.catalog(fromNode, fromPin, query)
            referenceTargets: node => blueprintModel.referenceTargets(node)
            definitionOf: node => blueprintModel.definition(node)
            describePin: (node, pin) => blueprintModel.pinHint(node, pin)
            favorites: blueprintModel.favoriteBlocks
            watchedPins: blueprintModel.watchedPins
            onMoved: (keys, dx, dy) => view.report(blueprintModel.move(keys, dx, dy))
            onConnectRequested: (from, fromPin, to, toPin) => view.report(blueprintModel.connectPins(from, fromPin, to, toPin))
            onRewireRequested: (node, pin, toNode, toPin) => view.report(blueprintModel.rewire(node, pin, toNode, toPin))
            onDisconnectRequested: (node, pin) => view.report(blueprintModel.disconnectPin(node, pin))
            onWireRemoved: wire => view.report(blueprintModel.removeWire(wire))
            onValueEdited: (node, pin, value) => view.report(blueprintModel.setValue(node, pin, value))
            onPickRequested: (node, pin, kind) => view.pick(node, pin, kind)
            onAddChosen: (id, x, y, fromNode, fromPin) => view.placed(blueprintModel.add(id, x, y, fromNode, fromPin))
            onDropped: (item, x, y, node, pin) => view.placed(blueprintModel.drop(item, x, y, node, pin))
            onInsertRequested: (wire, node) => view.placed(blueprintModel.insertOnWire(wire, node))
            onPromoteRequested: (node, pin) => view.report(blueprintModel.promoteToVariable(node, pin))
            onRemoveRequested: keys => view.report(blueprintModel.remove(keys))
            onDuplicateRequested: keys => view.report(blueprintModel.duplicate(keys))
            onCopyRequested: keys => view.bench.copyText(blueprintModel.copyText(keys))
            onPasteRequested: (x, y) => view.report(blueprintModel.paste(view.bench.clipboardText(), x, y))
            onUndoRequested: view.undo()
            onRedoRequested: view.redo()
            onFindRequested: view.openFind()
            onProfileFindRequested: view.openProfileFind()
            onFavoriteToggled: id => blueprintModel.toggleFavorite(id)
            onWatchToggled: (node, pin) => blueprintModel.toggleWatch(node, pin)
            onFindReferencesRequested: whats => view.findReferences((whats ?? []).length > 0 ? String(whats[0]) : "",
                                                                  false)
            onBookmarkSetRequested: number => view.setBookmark(number)
            onBookmarkJumpRequested: number => {
                if (!blueprintModel.jumpBookmark(number))
                    blueprintCanvas.showToast(qsTr("There is no bookmark on %1").arg(number))
            }
            onCollapseRequested: keys => view.report(blueprintModel.collapse(keys))
            onCollapseNodesRequested: keys => view.report(blueprintModel.collapseNodes(keys))
            onCollapseToMacroRequested: keys => view.report(blueprintModel.collapseToMacro(keys))
            onExpandRequested: node => view.report(blueprintModel.expandNode(node))
            onCommentRequested: keys => view.report(blueprintModel.addComment(keys))
            onCommentEdited: (key, changes) => view.report(blueprintModel.editComment(key, changes))
            onRerouteRequested: (wire, x, y) => view.report(blueprintModel.addReroute(wire, x, y))
            onArrangeRequested: {
                const problem = blueprintModel.arrange()
                view.report(problem)
                if (problem === "")
                    Qt.callLater(() => blueprintCanvas.revealTopLeft())
            }
            onAlignRequested: (keys, mode) => view.report(blueprintModel.alignNodes(keys, mode))
            onOpened: node => view.openNode(node)
            onBreakpointToggled: node => view.report(blueprintModel.toggleBreakpoint(node))
            onBreakpointEnabled: (node, on) => view.report(blueprintModel.enableBreakpoint(node, on))
            onMeasured: sizes => blueprintModel.measured(sizes)
            onViewEdited: (x, y, zoom) => blueprintModel.setView(x, y, zoom)
            onSelectionEdited: keys => blueprintModel.selection = keys
            onStateAdded: (x, y) => view.report(blueprintModel.addState(x, y))
            onTransitionRequested: (from, to) => view.report(blueprintModel.connectStates(from, to))
            onTransitionLabelEdited: (wire, text) => view.report(blueprintModel.setTransitionLabel(wire, text))
            onStateRenamed: (node, name) => view.report(blueprintModel.renameState(node, name))
            onStartStateSet: node => view.report(blueprintModel.setStart(node))
            onFixReplaceRequested: (node, control) => {
                replaceDialog.node = node
                replaceDialog.control = control
                replaceDialog.open()
            }
            onFixDeleteRequested: node => view.report(blueprintModel.remove([node]))
        }

        InlineAlert {
            id: migrationNotice

            objectName: "logicMigrationNotice"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: tabStrip.bottom
            anchors.leftMargin: Theme.space.md
            anchors.rightMargin: Theme.space.md
            anchors.topMargin: Theme.space.xs
            tone: view.migrationProblem !== "" ? "warn" : "info"
            visible: view.migrationShown && view.blueprintDocument !== null
            title: view.migrationProblem !== "" ? view.migrationProblem
                                                : qsTr("Each component now has a blueprint file of its own")
            detail: view.migrationDetail
            actionText: view.migrationProblem !== "" ? "" : qsTr("Undo the move")
            onActionTriggered: {
                const result = view.bench.undoMigration()
                view.migrationProblem = String(result.problem ?? "")
                view.migrationDetail = String(result.problemDetail ?? "")
                if (view.migrationProblem === "")
                    view.bench.dismissMigrationNotice()
            }

            Button {
                objectName: "logicMigrationClose"
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Theme.space.sm
                small: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                onClicked: view.bench.dismissMigrationNotice()
            }
        }

        InlineAlert {
            id: missingNotice

            objectName: "missingComponents"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: migrationNotice.visible ? migrationNotice.bottom + Theme.space.xs : tabStrip.bottom
            anchors.leftMargin: Theme.space.md
            anchors.rightMargin: Theme.space.md
            anchors.topMargin: Theme.space.xs
            tone: "bad"
            visible: view.blueprint && view.blueprintDocument !== null && view.missingBlocks.length > 0
            title: view.missingBlocks.length === 1
                   ? qsTr("A block uses a component that is no longer in the profile")
                   : qsTr("%1 blocks use components that are no longer in the profile").arg(view.missingBlocks.length)
            detail: view.missingBlocks.length === 1
                    ? (view.missingBlocks[0].problem ?? "")
                    : qsTr("Pick “Replace with another component…” or “Delete block” on each block with a warning mark.")
        }

        InlineAlert {
            readonly property var names: blueprintModel.diffRemoved.map(entry => String(entry.title ?? "") !== ""
                                                                                  ? String(entry.title)
                                                                                  : String(entry.key ?? ""))

            objectName: "logicDraftRemoved"
            visible: view.preview !== null && view.blueprint && view.blueprintDocument !== null && names.length > 0
            anchors.left: parent.left
            anchors.bottom: timelineBar.top
            anchors.margins: Theme.space.md
            width: Math.min(Theme.size.dialogWidth, parent.width - 2 * Theme.space.md)
            tone: "bad"
            title: qsTr("Removed in this draft: %n block(s)", "", names.length)
            detail: names.length > 6
                    ? names.slice(0, 5).join("\n") + "\n" + qsTr("and %n more", "", names.length - 5)
                    : names.join("\n")
        }

        BlueprintKeymap {
            id: keymap

            objectName: "logicKeymap"
            anchors.right: parent.right
            anchors.bottom: timelineBar.top
            anchors.rightMargin: Theme.space.md
            anchors.bottomMargin: Theme.space.md
            width: Theme.size.bpKeymap
            height: implicitHeight
            visible: view.blueprint && view.blueprintDocument !== null && view.currentKeyControl !== ""
            hints: {
                const files = view.bench.files
                return files !== null && view.blueprint ? view.bench.keymapHints() : []
            }
            current: view.currentKeyControl
            onControlChosen: control => {
                if (control !== "" && control !== view.currentKeyControl)
                    view.openControlFile(control)
            }
        }

        Text {
            objectName: "blueprintLoading"

            anchors.centerIn: parent
            visible: view.blueprint && blueprintModel.loading
            textFormat: Text.PlainText
            text: qsTr("Reading the blueprint…")
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.body.size
        }

        DebugBar {
            objectName: "logicDebugBar"
            anchors.horizontalCenter: blueprintCanvas.horizontalCenter
            anchors.top: blueprintCanvas.top
            anchors.topMargin: Theme.space.sm
            visible: view.bench.debugging && blueprintCanvas.visible
            running: view.bench.debugging
            paused: view.debugPause !== null
            pausedTitle: view.debugPause !== null ? view.debugTitle(view.debugPause) : ""
            problem: view.bench.debugProblem
            shortcutsEnabled: view.visible && view.blueprint && view.debugPause !== null
            onContinueClicked: view.step(0)
            onStepOverClicked: view.step(1)
            onStepIntoClicked: view.step(2)
            onStepOutClicked: view.step(3)
            onStopClicked: view.bench.debug(false)
        }

        BlueprintDebugLists {
            id: debugLists

            objectName: "logicDebugLists"
            anchors.right: parent.right
            anchors.top: tabStrip.bottom
            anchors.rightMargin: Theme.space.md
            anchors.topMargin: Theme.space.md
            width: Theme.size.workbenchSidebar
            height: Math.min(implicitHeight, Math.max(0, parent.height - tabStrip.height - 2 * Theme.space.md))
            visible: view.bench.debugging && view.blueprint && blueprintCanvas.visible
            breakpoints: blueprintModel.breakpointRows
            watches: blueprintModel.watches
            values: blueprintModel.watchValues
            current: blueprintModel.pausedNode
            onBreakpointChosen: position => blueprintModel.focusNode(position)
            onBreakpointsCleared: blueprintModel.clearBreakpoints()
            onWatchChosen: node => blueprintModel.focusNode(node)
            onWatchRemoved: (node, pin) => blueprintModel.removeWatch(node, pin)
        }

        DebugTimeline {
            id: timelineBar

            objectName: "logicTimeline"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            visible: view.recordShown
            height: visible ? implicitHeight : 0
            span: view.timelineData.span ?? ({ start: 0, end: 0 })
            playhead: view.timelineData.playhead ?? 0
            live: view.record.opened || (view.timelineData.live ?? true)
            frames: view.timelineData.frames ?? []
            steps: view.timelineData.steps ?? []
            lanes: view.timelineData.lanes ?? []
            onSeeked: at => view.record.seek(at)
            onLiveClicked: view.record.goLive()
            onSaveClicked: view.bench.saveDebugRecord()
        }
    }

    BlueprintResults {
        id: compileResults

        onNodeChosen: node => view.goToNode(node)
    }

    BlueprintFindBar {
        id: findBar

        anchors.top: canvas.top
        anchors.right: canvas.right
        anchors.topMargin: tabStrip.height + Theme.space.md
        anchors.rightMargin: Theme.space.md
        visible: view.finding
        z: 2
        search: query => blueprintModel.find(query)
        onNodeChosen: node => view.goToNode(node)
        onAllRequested: {
            view.closeFind()
            view.openProfileFind()
        }
        onClosed: view.closeFind()
    }

    BlueprintModel {
        id: blueprintModel

        asynchronous: true
        bench: view.bench
        document: view.blueprint ? view.blueprintDocument : null
        diffBase: view.preview !== null && view.blueprintDocument !== null
                  ? view.preview.liveTextOf(view.blueprintDocument.path) : ""
        onPulse: (node, wire) => blueprintCanvas.pulse(node, wire)
        onToast: text => blueprintCanvas.showToast(text)
    }

    Dialog {
        id: unsaved

        objectName: "unsavedFileDialog"
        title: qsTr("Save the changes to %1?").arg(view.documentName(view.closing))
        acceptText: qsTr("Save")
        alternativeText: qsTr("Don't save")
        rejectText: qsTr("Cancel")
        onAccepted: {
            const index = view.closing
            if (index >= 0 && view.bench.save(index))
                view.bench.closeDocument(index)
        }
        onAlternativeChosen: {
            const index = view.closing
            if (index >= 0)
                view.bench.closeDocument(index)
        }
        onRejected: DeviceManager.cancelPendingQuit()
        onClosed: view.closing = -1
    }

    Dialog {
        id: replaceDialog

        objectName: "replaceControlDialog"
        property string node
        property string control
        property var choices: []
        property int chosen: -1
        title: qsTr("Replace “%1” with another component").arg(replaceDialog.control)
        acceptText: qsTr("Replace")
        rejectText: qsTr("Cancel")
        onOpened: {
            replaceDialog.choices = blueprintModel.controls()
            replaceDialog.chosen = replaceDialog.choices.length > 0 ? 0 : -1
        }
        onAccepted: {
            if (replaceDialog.node !== "" && replaceDialog.chosen >= 0
                    && replaceDialog.chosen < replaceDialog.choices.length)
                view.report(blueprintModel.replaceControl(replaceDialog.node, replaceDialog.control,
                                                          replaceDialog.choices[replaceDialog.chosen].id))
        }
        onClosed: {
            replaceDialog.node = ""
            replaceDialog.control = ""
        }

        Column {
            width: parent.width
            spacing: Theme.space.md

            Select {
                id: choice

                width: parent.width
                Accessible.name: qsTr("Component")
                model: replaceDialog.choices.map(entry => entry.name + " · " + entry.type)
                currentIndex: replaceDialog.chosen
                onActivated: index => replaceDialog.chosen = index
            }
        }
    }

    Menu {
        id: sidebarMenu

        property var renameAfter: null

        objectName: "bpSidebarMenu"
        parent: T.Overlay.overlay
        onClosed: {
            const item = sidebarMenu.renameAfter
            sidebarMenu.renameAfter = null
            if (item !== null)
                blueprintSidebar.startRename(item)
        }
    }

    Menu {
        id: interfaceMenu

        objectName: "bpInterfaceMenu"
        parent: T.Overlay.overlay
    }

    Component {
        id: menuItemMaker

        MenuItem {}
    }

    Component {
        id: menuSeparatorMaker

        MenuSeparator {}
    }

    Dialog {
        id: interfaceDialog

        objectName: "newInterfaceDialog"
        title: qsTr("New blueprint interface")
        acceptText: qsTr("Create")
        rejectText: qsTr("Cancel")
        onOpened: interfaceField.forceActiveFocus()
        onClosed: interfaceField.text = ""
        onAccepted: {
            const index = view.bench.newInterface(interfaceField.text.trim())
            if (index >= 0)
                view.bench.current = index
        }

        TextField {
            id: interfaceField

            objectName: "newInterfaceName"
            width: parent.width
            placeholderText: qsTr("Name, such as Damageable")
            Accessible.name: qsTr("Name")
            onAccepted: interfaceDialog.accept()
        }
    }

    Toast {
        id: toast
    }

    Component {
        id: variableEditorComponent

        VariableEditor {
            id: variableEditor

            spec: blueprintModel.variableEditor
            onSaved: spec => {
                variableEditor.problem = blueprintModel.saveVariable(spec)
            }
            onRemoved: {
                variableEditor.problem = blueprintModel.removeVariable(blueprintModel.variableEditor.key ?? "")
            }
            onCancelled: blueprintModel.closeVariable()
        }
    }

    T.Popup {
        id: variablePopup

        objectName: "bpVariablePopup"
        parent: T.Overlay.overlay
        anchors.centerIn: parent
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        modal: true
        focus: true
        closePolicy: T.Popup.CloseOnEscape
        padding: Theme.space.lg
        background: PopupSurface {}

        property bool editorWanted: false

        contentItem: Loader {
            id: variableContent

            active: variablePopup.editorWanted
            sourceComponent: variableEditorComponent
        }

        onClosed: {
            blueprintModel.closeVariable()
            variablePopup.editorWanted = false
        }
    }

    Component {
        id: timelineEditorComponent

        TimelineEditor {
            id: timelineEditor

            nodeKey: view.timelineKey
            model: blueprintModel
        }
    }

    SettingsSheet {
        id: timelineSheet

        objectName: "bpTimelinePopup"
        implicitWidth: Theme.size.timelineSheet
        iconName: "timer"
        tone: "azure"
        title: timelineSheet.editor !== null ? timelineSheet.editor.title : ""
        subtitle: timelineSheet.editor !== null ? timelineSheet.editor.summary : ""

        readonly property TimelineEditor editor: timelineContent.item as TimelineEditor

        Loader {
            id: timelineContent

            Layout.fillWidth: true
            active: view.timelineKey !== ""
            sourceComponent: timelineEditorComponent
        }

        onClosed: view.timelineKey = ""
    }

    Connections {
        target: blueprintModel

        function onVariableEditorChanged() {
            const open = Object.keys(blueprintModel.variableEditor ?? ({})).length > 0
            const editor = variableContent.item as VariableEditor
            if (editor !== null)
                editor.problem = ""
            if (open && !variablePopup.opened) {
                variablePopup.editorWanted = true
                variablePopup.open()
            } else if (!open && variablePopup.opened) {
                variablePopup.close()
            }
        }
    }

    Component.onCompleted: {
        view.bench.setColors(view.codeColors)
        if (view.bench.count === 0 && view.bench.hasLogic)
            view.openInitial()
    }

    function openInitial() {
        if (view.bench.count > 0)
            return
        const migration = view.bench.migration ?? ({})
        if (migration.needed === true) {
            const result = view.bench.migrate()
            if (String(result.problem ?? "") !== "") {
                view.report(String(result.problem))
                return
            }
        }
        view.bench.openLogicEntry()
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "logicTour"
        tourKey: "logic"
        settings: AppSettings
        startWhen: view.visible && view.blueprint && !AppSettings.toursQuiet
        steps: [
            {
                centered: true,
                title: qsTr("The logic view"),
                text: qsTr("Logic lets keys do more: a combo on one press, a tap when a picture shows up, a "
                           + "different move depending on what is happening. A blueprint draws the logic as "
                           + "blocks and is a file of its own; code files stay code.")
            },
            {
                target: blueprintSidebar,
                title: qsTr("My blueprint"),
                text: qsTr("Components, variables, functions, the function library and the pages are here. Click a "
                           + "component to open its own file, where its key events go.")
            },
            {
                target: blueprintCanvas,
                title: qsTr("Place a block"),
                text: qsTr("Right-click an empty spot, or drag an item from the left, to place a block. Rest the "
                           + "mouse on a block in the list to see what it does. Try it: place one.")
            },
            {
                target: blueprintCanvas,
                title: qsTr("Connect the blocks"),
                text: qsTr("Drag from the white arrow on the right of a block to the left of the next one; the "
                           + "blocks run from left to right. The colored dots carry values and connect the same "
                           + "way.")
            },
            {
                target: pagesStrip,
                title: qsTr("Pages"),
                text: qsTr("Each event graph, function and state machine has a page of its own; switch between "
                           + "them here.")
            },
            {
                target: scriptSidebar,
                optional: true,
                title: qsTr("Run and debug"),
                text: qsTr("Run starts the logic on the phone, Run on a recording tests it against a recorded video, "
                           + "and the live list shows what each component is doing. Set breakpoints on blocks to "
                           + "watch the values step by step.")
            },
            {
                target: consolePanel,
                optional: true,
                title: qsTr("Console, problems and references"),
                text: qsTr("Logs go to the console. Mistakes are listed under Problems; click one to go to it.")
            },
            {
                centered: true,
                title: qsTr("Start building"),
                text: qsTr("Not sure what a block does? Rest the mouse on it, or ask the AI assistant at the bottom "
                           + "right. Help can replay this tour.")
            }
        ]
        advance: {
            switch (tour.step) {
            case 2:
                return view.tourNodes > view.tourBaseNodes
            case 3:
                return view.tourWires > view.tourBaseWires
            }
            return false
        }
        onStarted: {
            view.tourBaseNodes = view.tourNodes
            view.tourBaseWires = view.tourWires
        }

        function startTour() {
            tour.restart()
        }
    }
}
