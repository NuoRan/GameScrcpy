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
    property string timelineKey: ""
    property var keymapHints: []
    readonly property string selectionText: {
        if (view.blueprint) {
            const details = blueprintModel.details ?? {}
            return [details.title ?? "", details.subtitle ?? ""].filter(part => part !== "").join(" — ")
        }
        return view.currentEditor !== null ? view.currentEditor.document.path : ""
    }
    property int editorsBuilt: 0
    readonly property ScriptWorkbenchEditor currentEditor: view.editorsBuilt > 0 && view.bench.current >= 0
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
        const item = blueprintSidebar.currentItem
        const what = item !== null ? view.referenceWhat(String(item.section ?? ""), String(item.item ?? "")) : ""
        if (what !== "")
            view.findReferences(what, false)
        else
            blueprintModel.showReferences()
    }

    function showFunctionReferences(entry) {
        if (entry === null || entry === undefined)
            return
        const rows = entry.rows ?? []
        if (rows.length === 0)
            return
        consolePanel.functionReferences = {
            name: String(entry.name ?? ""),
            count: Number(entry.count ?? rows.length),
            rows: rows
        }
        consolePanel.show(2)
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
        sidebarMenu.openAt(sidebarMenu.parent, at.x, at.y)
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
        const at = canvas.mapToItem(view, canvas.width, tabStrip.height + Theme.space.md)
        findBar.x = Math.max(Theme.space.sm, Math.min(view.width - findBar.width - Theme.space.sm,
                                                     at.x - Theme.space.md - findBar.width))
        findBar.y = Math.max(Theme.space.sm, Math.min(view.height - findBar.height - Theme.space.sm, at.y))
        findBar.open()
        findBar.focusField()
    }

    function closeFind() {
        findBar.close()
    }

    function showResults() {
        compileResults.results = blueprintModel.results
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
        interfaceMenu.openAtCursor()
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
        else if (section === "code")
            view.makeNew("code")
    }

    property bool screenStaged: false
    readonly property bool screenWanted: !view.screenStaged && view.visible
                                         && /^L1\.([2-9]|1[01])$/.test(MirrorRequests.screen)
                                         && (view.blueprint || MirrorRequests.screen === "L1.7")

    function stageScreen() {
        if (view.screenStaged || MirrorRequests.screenAnnounced)
            return
        view.screenStaged = true
        switch (MirrorRequests.screen) {
        case "L1.4":
            blueprintCanvas.showPicker(0.45, 0.4)
            break
        case "L1.5":
            blueprintModel.newVariable()
            break
        case "L1.6":
            blueprintSidebar.addTo("structs")
            break
        case "L1.7":
            view.makeNew("code")
            break
        case "L1.8":
            view.bench.debug(true)
            break
        case "L1.9":
            view.openFind()
            break
        }
        MirrorRequests.announceScreen(view, MirrorRequests.screen)
    }

    onScreenWantedChanged: {
        if (view.screenWanted)
            Qt.callLater(view.stageScreen)
    }

    onCodeColorsChanged: view.bench.setColors(view.codeColors)
    onBlueprintDocumentChanged: view.closeFind()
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
        islands: true
        leftOpen: true
        bottomOpen: true
        bottomSize: consolePanel.open ? Theme.size.workbenchBottom : consolePanel.barHeight

        leftContent: [
            Item {
                id: keymapBox

                readonly property string currentKey: view.blueprintDocument !== null ? view.blueprintDocument.keyControl : ""

                objectName: "logicKeymap"
                width: parent.width
                height: view.keymapHints.length > 0 ? keymapPicture.y + keymapPicture.height + Theme.space.sm - Theme.space.xxs : 0
                visible: view.keymapHints.length > 0

                Text {
                    x: Theme.space.md
                    y: Theme.space.md
                    textFormat: Text.PlainText
                    text: qsTr("Key map")
                    color: Theme.colors.textTertiary
                    font: Theme.type.micro.font
                }

                Rectangle {
                    id: keymapPicture

                    x: Theme.space.md
                    y: Theme.space.md + Theme.type.micro.lineHeight + Theme.space.sm
                    width: parent.width - 2 * Theme.space.md
                    height: Theme.size.keymapThumb
                    radius: Theme.radius.thumb
                    color: Theme.colors.videoBackdrop
                    clip: true

                    ThumbnailView {
                        anchors.fill: parent
                        visible: view.bench.hasThumbnail
                        radius: Theme.radius.thumb
                        image: view.bench.thumbnail
                    }

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius.thumb
                        color: Theme.glass.keymapDim
                    }

                    Repeater {
                        model: view.keymapHints

                        delegate: Rectangle {
                            id: keyDot

                            required property var modelData
                            readonly property string label: String(((keyDot.modelData.keys ?? [])[0] ?? {}).text ?? "")
                            readonly property bool chosen: keyDot.modelData.id === keymapBox.currentKey

                            objectName: "keymapKey"
                            x: keyDot.modelData.x / 1000 * keymapPicture.width - width / 2
                            y: keyDot.modelData.y / 1000 * keymapPicture.height - height / 2
                            width: Theme.size.keymapKey
                            height: Theme.size.keymapKey
                            radius: width / 2
                            color: Theme.colors.keyHintFill
                            border.width: keyDot.chosen ? Theme.size.focusRing : Theme.size.stroke
                            border.color: keyDot.chosen ? Theme.colors.accent : Theme.colors.keyHintStroke

                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Open the logic of %1").arg(keyDot.label)
                            Accessible.onPressAction: view.openKey(keyDot.modelData.id)

                            Shadows {
                                anchors.fill: parent
                                z: -1
                                visible: keyDot.chosen
                                radius: width / 2
                                specs: Theme.glass.keyCapSelectedGlow
                            }

                            Text {
                                anchors.centerIn: parent
                                width: parent.width - Theme.space.xxs
                                horizontalAlignment: Text.AlignHCenter
                                textFormat: Text.PlainText
                                text: keyDot.label
                                elide: Text.ElideRight
                                color: Theme.colors.keyHintText
                                font: Theme.type.keyMini.font
                            }

                            HoverHandler {
                                cursorShape: Qt.PointingHandCursor
                            }

                            TapHandler {
                                onTapped: view.openKey(keyDot.modelData.id)
                            }
                        }
                    }
                }
            },
            ScriptWorkbenchTree {
                id: fileTree

                y: keymapBox.height
                width: parent.width
                height: view.blueprint ? Math.min(fileTree.wantedHeight, (parent.height - y) / 2) : parent.height - y
                bench: view.bench
                onOpened: path => view.bench.open(path)
            },
            BlueprintSidebar {
                id: blueprintSidebar

                objectName: "blueprintSidebar"
                y: fileTree.y + fileTree.height + Theme.space.sm - Theme.space.xxs
                width: parent.width
                height: Math.max(0, parent.height - y)
                visible: view.blueprint
                title: view.blueprintDocument !== null
                       ? qsTr("My blueprint · %1").arg(view.blueprintDocument.name.replace(/\.gsbp$/, ""))
                       : qsTr("My blueprint")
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
                    height: view.record.opened ? Theme.space.md + Theme.size.buttonTiny + Theme.space.xs : 0
                    visible: view.record.opened

                    Icon {
                        id: recordIcon

                        x: Theme.space.md + Theme.space.xxs
                        anchors.verticalCenter: closeRecord.verticalCenter
                        name: "history"
                        color: Theme.colors.accentText
                    }

                    Text {
                        anchors.left: recordIcon.right
                        anchors.leftMargin: Theme.space.sm
                        anchors.right: closeRecord.left
                        anchors.rightMargin: Theme.space.sm
                        anchors.verticalCenter: closeRecord.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Debug record · %1").arg(view.record.name)
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }

                    Button {
                        id: closeRecord

                        objectName: "closeDebugRecord"
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space.md + Theme.space.xxs
                        y: Theme.space.md
                        tiny: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Close")
                        toolTip: description
                        onClicked: view.record.close()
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
                bench: view.bench
                blueprintMode: view.blueprint
                blueprintProblems: blueprintModel.results
                timelineAvailable: view.recordShown
                externalReferences: view.blueprint
                onJumped: (path, line, column) => view.jump(path, line, column)
                onBlueprintProblemChosen: (page, node) => {
                    if (node !== "") {
                        blueprintModel.focusNode(node)
                    } else if (page !== "") {
                        blueprintModel.page = page
                    }
                }
                onBlueprintReferenceChosen: (file, page, node) => view.openReference(file, page, node)
                onReferencesTabOpened: {
                    if (consolePanel.functionReferences !== null) {
                        consolePanel.functionReferences = null
                        if (view.blueprint)
                            view.openReferencesTab()
                        return
                    }
                    view.openReferencesTab()
                }
            },
            BlueprintReferences {
                id: blueprintReferences

                objectName: "blueprintReferencesPanel"
                anchors.fill: parent
                anchors.topMargin: consolePanel.bodyTop
                visible: view.blueprint && consolePanel.open && consolePanel.page === 2
                references: blueprintModel.blueprintReferences
                onScopeChosen: whole => blueprintModel.setReferenceScope(whole)
                onRowChosen: (file, page, node) => view.openReference(file, page, node)
                onTextSearched: query => blueprintModel.findInProfile(query)
                onClosed: {
                    blueprintModel.closeReferences()
                    consolePanel.open = false
                }
            },
            DebugTimeline {
                id: timelineBar

                objectName: "logicTimeline"
                anchors.fill: parent
                anchors.topMargin: consolePanel.bodyTop
                visible: view.recordShown && consolePanel.open && consolePanel.page === 3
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
        ]
    }

    Connections {
        target: view.bench

        function onFilesChanged() {
            view.keymapHints = view.bench.keymapHints()
        }

        function onCurrentChanged() {
            consolePanel.functionReferences = null
        }
    }

    onRecordShownChanged: {
        if (view.recordShown)
            consolePanel.show(3)
        else if (consolePanel.page === 3)
            consolePanel.page = 0
    }

    readonly property bool referencesOpen: blueprintModel.blueprintReferences.open === true

    onReferencesOpenChanged: {
        if (view.referencesOpen)
            consolePanel.show(2)
    }

    function openKey(id: string) {
        const index = view.bench.openKeyFile(id)
        if (index >= 0)
            view.bench.current = index
    }

    Item {
        id: canvas

        objectName: "codeCanvas"
        x: frame.canvasRect.x
        y: frame.canvasRect.y
        width: frame.canvasRect.width
        height: frame.canvasRect.height
        clip: true

        Item {
            id: tabStrip

            objectName: "documentTabs"
            width: parent.width
            height: fileTabs.height + (view.blueprint && view.blueprintDocument !== null ? pagesStrip.height : 0)

            Rectangle {
                y: fileTabs.height - height
                width: parent.width
                height: Theme.size.stroke
                color: Theme.glass.divider
            }

            Flickable {
                id: fileTabs

                anchors.left: parent.left
                anchors.top: parent.top
                anchors.right: stripTools.left
                anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                anchors.rightMargin: Theme.space.sm
                height: Theme.size.fileTabs
                clip: true
                contentWidth: tabRow.width
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.HorizontalFlick

                Row {
                    id: tabRow

                    anchors.bottom: parent.bottom
                    height: Theme.size.fileTab
                    spacing: Theme.space.xxs

                    Repeater {
                        model: view.bench.documents

                        delegate: Item {
                            id: tab

                            required property ScriptDocument document
                            required property int index
                            readonly property bool current: index === view.bench.current
                            readonly property bool code: !tab.document.image && !tab.document.recorded
                                                         && !tab.document.path.endsWith(".gsbp")

                            objectName: "documentTab"
                            width: tabContent.implicitWidth + 2 * (Theme.space.sm + Theme.space.xxs)
                            height: tabRow.height

                            Shadows {
                                anchors.fill: tabFace
                                visible: tab.current
                                radius: Theme.radius.fileTab
                                specs: Theme.glass.cardShadow
                            }

                            Rectangle {
                                id: tabFace

                                anchors.fill: parent
                                topLeftRadius: Theme.radius.fileTab
                                topRightRadius: Theme.radius.fileTab
                                color: tab.current ? Theme.glass.card
                                                   : tabHover.hovered ? Theme.colors.stateHover : "transparent"
                            }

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

                                x: Theme.space.sm + Theme.space.xxs
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.xs + Theme.space.xxs + Theme.size.stroke

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: tab.document.image ? "camera" : tab.document.recorded ? "history"
                                          : tab.code ? "code" : "workflow"
                                    color: tab.code ? Theme.colors.bpText : Theme.colors.textSecondary
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: tab.document.name
                                    color: tab.current ? Theme.colors.textPrimary : Theme.colors.textSecondary
                                    font: Theme.type.small.font
                                }

                                Rectangle {
                                    objectName: "unsavedMark"
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: tab.document.dirty
                                    width: Theme.size.pillDot
                                    height: width
                                    radius: width / 2
                                    color: Theme.colors.accent
                                    Accessible.role: Accessible.StaticText
                                    Accessible.name: qsTr("Not saved")
                                }

                                T.AbstractButton {
                                    id: closeTab

                                    objectName: "closeTab"
                                    anchors.verticalCenter: parent.verticalCenter
                                    implicitWidth: Theme.size.icon
                                    implicitHeight: Theme.size.icon
                                    hoverEnabled: true
                                    focusPolicy: Qt.NoFocus
                                    Accessible.name: qsTr("Close %1").arg(tab.document.name)
                                    onClicked: view.closeTab(tab.index)

                                    contentItem: Icon {
                                        name: "x"
                                        color: closeTab.hovered ? Theme.colors.textPrimary : Theme.colors.textDisabled
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Row {
                id: stripTools

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.sm + Theme.space.xxs
                y: fileTabs.height - Theme.size.fileTab + (Theme.size.fileTab - height) / 2
                spacing: Theme.space.xs + Theme.space.xxs
                visible: view.blueprint && !blueprintModel.loading

                Button {
                    objectName: "findReferences"
                    anchors.verticalCenter: parent.verticalCenter
                    tiny: true
                    tone: "ghost"
                    iconName: "search"
                    text: qsTr("Find references")
                    onClicked: view.openProfileFind()
                }

                BlueprintStatusChip {
                    id: compileChip

                    anchors.verticalCenter: parent.verticalCenter
                    status: blueprintModel.compileState
                    errorCount: blueprintModel.errorCount
                    warningCount: blueprintModel.warningCount
                    onClicked: view.showResults()
                }
            }

            BlueprintPages {
                id: pagesStrip

                objectName: "blueprintPages"
                anchors.left: parent.left
                anchors.top: fileTabs.bottom
                anchors.right: parent.right
                anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                anchors.rightMargin: Theme.space.sm + Theme.space.xxs
                height: Theme.size.pageTabs
                visible: view.blueprint && view.blueprintDocument !== null
                pages: blueprintModel.pages
                crumbs: blueprintModel.crumbs
                current: blueprintModel.page
                parentTitle: blueprintModel.parentClass.title ?? ""
                onPageChosen: key => blueprintModel.page = key
                onCrumbChosen: key => blueprintModel.page = key
                onParentChosen: view.openParent()
                onPageRenamed: (key, name) => view.report(blueprintModel.renameMember("graph:" + key, name))
                deletePage: key => {
                    const problem = blueprintModel.deleteMember("graph:" + key)
                    if (problem !== "")
                        view.report(problem)
                    return problem
                }
                undoDelete: () => view.undo()
                history: blueprintModel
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
                    onFunctionReferencesRequested: entry => view.showFunctionReferences(entry)
                }

                onCountChanged: view.settleJump()
                onItemAdded: view.editorsBuilt += 1
                onItemRemoved: view.editorsBuilt -= 1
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
                    font: Theme.type.sub.font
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
                font: Theme.type.body.font
            }
        }

        Rectangle {
            id: machinePill

            readonly property var run: blueprintModel.machineRun ?? ({})
            property real now: Date.now()

            objectName: "machineRunPill"
            z: 2
            anchors.top: blueprintCanvas.top
            anchors.horizontalCenter: blueprintCanvas.horizontalCenter
            anchors.topMargin: Theme.space.md
            visible: blueprintCanvas.visible && machinePill.run.running === true
            width: machineRow.implicitWidth + 2 * Theme.space.md
            height: Theme.size.buttonSmall
            radius: height / 2
            color: Theme.glass.thick
            border.width: Theme.size.stroke
            border.color: Theme.colors.accentLine

            Timer {
                interval: Theme.motion.tick
                repeat: true // source-rule-allow R9: the pill shows how long the machine has been in its state
                running: machinePill.visible
                onTriggered: machinePill.now = Date.now()
            }

            Row {
                id: machineRow

                anchors.centerIn: parent
                spacing: Theme.space.sm

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.pillDot
                    height: width
                    radius: width / 2
                    color: Theme.colors.accent
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("%1 · %2").arg(machinePill.run.machineTitle ?? "").arg(machinePill.run.state ?? "")
                    color: Theme.colors.textPrimary
                    font: Theme.type.capStrong.font
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: {
                        const seconds = Math.max(0, Math.floor((machinePill.now - (machinePill.run.since ?? machinePill.now)) / 1000))
                        return String(Math.floor(seconds / 60)).padStart(2, "0") + ":" + String(seconds % 60).padStart(2, "0")
                    }
                    color: Theme.colors.accentText
                    font: Theme.type.cap.figures
                }
            }
        }
        BlueprintCanvas {
            id: blueprintCanvas

            objectName: "logicBlueprint"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: missingNotice.hasMissing ? missingNotice.bottom + Theme.space.sm : tabStrip.bottom
            anchors.bottom: parent.bottom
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
            onInsertBlockRequested: (wire, block) => view.placed(blueprintModel.insertBlockOnWire(wire, block))
            onPromoteRequested: (node, pin) => view.report(blueprintModel.promoteToVariable(node, pin))
            onRemoveRequested: keys => view.report(blueprintModel.remove(keys))
            onReconnectRequested: keys => view.report(blueprintModel.removeAndReconnect(keys))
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

            objectName: "migrationNotice"
            z: 3
            anchors.left: blueprintCanvas.left
            anchors.top: blueprintCanvas.top
            anchors.leftMargin: Theme.space.lg
            anchors.topMargin: Theme.space.md
            width: Math.max(0, blueprintCanvas.width - Theme.space.lg - Theme.size.migrationRight)
            visible: blueprintCanvas.visible && view.bench.migration.notice === true
            tone: "info"
            compact: true
            title: qsTr("This profile's logic is now split into one file per key")
            detail: qsTr("The variables and functions of the old main file moved to “Global”.")
            technicalDetail: view.bench.migration.problemDetail ?? ""

            Button {
                objectName: "undoMigration"
                tiny: true
                tone: "ghost"
                text: qsTr("Undo")
                onClicked: view.report(String(view.bench.undoMigration().problem ?? ""))
            }

            Button {
                objectName: "dismissMigration"
                tiny: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                toolTip: description
                onClicked: view.bench.dismissMigrationNotice()
            }
        }

        InlineAlert {
            id: missingNotice

            objectName: "missingComponents"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: tabStrip.bottom
            anchors.leftMargin: Theme.space.md
            anchors.rightMargin: Theme.space.md
            anchors.topMargin: Theme.space.xs
            tone: "bad"
            readonly property bool hasMissing: view.blueprint && view.blueprintDocument !== null && view.missingBlocks.length > 0
            visible: hasMissing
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
            anchors.bottom: parent.bottom
            anchors.margins: Theme.space.md
            width: Math.min(Theme.size.dialogWidth, parent.width - 2 * Theme.space.md)
            tone: "bad"
            title: qsTr("Removed in this draft: %n block(s)", "", names.length)
            detail: names.length > 6
                    ? names.slice(0, 5).join("\n") + "\n" + qsTr("and %n more", "", names.length - 5)
                    : names.join("\n")
        }

        Text {
            objectName: "blueprintLoading"

            anchors.centerIn: parent
            visible: view.blueprint && blueprintModel.loading
            textFormat: Text.PlainText
            text: qsTr("Reading the blueprint…")
            color: Theme.colors.textTertiary
            font: Theme.type.body.font
        }

        DebugBar {
            id: debugBar

            objectName: "logicDebugBar"
            anchors.horizontalCenter: blueprintCanvas.horizontalCenter
            anchors.top: blueprintCanvas.top
            anchors.topMargin: Theme.space.md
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
            anchors.top: debugBar.bottom
            anchors.rightMargin: Theme.space.md
            anchors.topMargin: Theme.space.sm
            width: Theme.size.debugLists
            height: Math.min(implicitHeight, Math.max(0, parent.height - debugBar.y - debugBar.height - Theme.space.sm - Theme.space.md))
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
    }

    BlueprintResults {
        id: compileResults

        onNodeChosen: node => view.goToNode(node)
    }

    BlueprintFindBar {
        id: findBar

        search: query => blueprintModel.find(query)
        onNodeChosen: node => view.goToNode(node)
        onAllRequested: {
            view.closeFind()
            view.openProfileFind()
        }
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

        readonly property bool creating: (blueprintModel.variableEditor.key ?? "") === ""
        readonly property PopupFollower follower: PopupFollower {
            target: variablePopup
            pressOutside: variablePopup.creating ? PopupFollower.Closes : PopupFollower.Stays
        }
        property point spot: Qt.point(0, 0)

        objectName: "bpVariablePopup"
        parent: T.Overlay.overlay
        x: variablePopup.creating && parent
           ? Math.min(variablePopup.spot.x, parent.width - width - Theme.space.sm)
           : parent ? (parent.width - width) / 2 : 0
        y: variablePopup.creating && parent
           ? Math.max(Theme.space.sm, Math.min(variablePopup.spot.y, parent.height - height - Theme.space.sm))
           : parent ? (parent.height - height) / 2 : 0
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        modal: !variablePopup.creating
        dim: !variablePopup.creating
        focus: true
        closePolicy: T.Popup.CloseOnEscape
        topPadding: variablePopup.creating ? Theme.space.md : Theme.size.dialogPadding
        bottomPadding: topPadding
        leftPadding: variablePopup.creating ? Theme.space.md + Theme.space.xxs : Theme.size.dialogPadding
        rightPadding: leftPadding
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

        function onPageChanged() {
            view.closeFind()
        }

        function onVariableEditorChanged() {
            const open = Object.keys(blueprintModel.variableEditor ?? ({})).length > 0
            const editor = variableContent.item as VariableEditor
            if (editor !== null)
                editor.problem = ""
            if (open && !variablePopup.opened) {
                variablePopup.spot = blueprintSidebar.anchorOf("vars")
                variablePopup.editorWanted = true
                variablePopup.open()
            } else if (!open && variablePopup.opened) {
                variablePopup.close()
            }
        }
    }

    function adopt() {
        view.bench.setColors(view.codeColors)
        view.keymapHints = view.bench.keymapHints()
        if (view.bench.count === 0 && view.bench.hasLogic)
            view.openInitial()
    }

    onBenchChanged: {
        unsaved.close()
        timelineSheet.close()
        view.debugPause = null
        view.pendingJump = null
        view.focusWaiting = false
        view.closing = -1
        view.closeFind()
        view.timelineKey = ""
        view.adopt()
    }

    Component.onCompleted: {
        view.adopt()
        if (view.screenWanted)
            Qt.callLater(view.stageScreen)
    }

    function openInitial() {
        if (view.bench.count > 0)
            return
        view.bench.openLogicEntry()
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "logicTour"
        tourKey: "logic"
        title: qsTr("The logic view")
        settings: AppSettings
        startWhen: view.visible && view.blueprint && !AppSettings.toursQuiet
        steps: [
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
