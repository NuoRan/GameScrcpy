import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Blueprint

Item {
    id: root

    width: 1200
    height: 1800
    property var deletedPageKeys: []

    QtObject {
        id: historyProbe

        signal historyChanged()
    }

    BlueprintMock {
        id: mock
    }

    BlueprintSidebar {
        id: sidebar

        width: Theme.size.workbenchLeft
        height: 680
        sections: mock.sidebar
    }

    BlueprintPages {
        id: pages

        x: sidebar.width
        width: 600
        pages: mock.pages
        crumbs: [{ key: "", title: "刷副本" }, { key: "fn:run", title: "run" }, { key: "machine:3:5", title: "状态机" }]
        current: "machine:3:5"
    }

    BlueprintPages {
        id: componentTabs

        objectName: "componentTabs"
        x: 0
        y: 690
        width: 700
        pages: mock.pages
        current: mock.page
        onPageChosen: key => mock.open(key)
        onCrumbChosen: key => mock.open(key)
    }

    BlueprintPages {
        id: renameTabs

        objectName: "renameTabs"
        x: 0
        y: 740
        width: 420
        pages: [{ key: "g1", title: "Events", icon: "workflow", kind: "events" },
                { key: "g2", title: "Battle", icon: "workflow", kind: "events" },
                { key: "m1", title: "Idle", icon: "workflow", kind: "machine" }]
        current: "g1"
    }

    BlueprintPages {
        id: switchingTabs

        objectName: "switchingTabs"
        x: 440
        y: 740
        width: 420
        property var shownPages: [{ key: "s1", title: "Events", icon: "workflow", kind: "events" },
                                  { key: "s2", title: "Battle", icon: "workflow", kind: "events" }]
        property string shownPage: "s1"
        pages: shownPages
        current: shownPage
        onPageChosen: key => {
            switchingTabs.shownPage = key
            switchingTabs.shownPages = switchingTabs.shownPages.slice()
        }
    }

    Connections {
        target: sidebar

        function onItemActivated(item: var) {
            const key = item.item ?? ""
            if (key.startsWith("control:"))
                mock.open(key)
        }
    }

    BlueprintCanvas {
        id: canvas

        x: sidebar.width
        y: pages.height
        width: 600
        height: 600
        graph: mock.eventGraph()
    }

    BlueprintDetails {
        id: details

        x: canvas.x + canvas.width
        width: Theme.size.workbenchRight
        height: 900
    }

    VariableEditor {
        id: variableEditor

        y: 900
        spec: ({})
    }

    TypeEditor {
        id: typeEditorProbe

        objectName: "bpTypeEditorProbe"
        model: null
    }

    BlueprintSidebar {
        id: modelSidebar

        objectName: "modelSidebar"
        y: 900
        width: Theme.size.workbenchLeft
        height: 600
        sections: mock.sidebar
        model: mock
    }

    BlueprintSidebar {
        id: emptySidebar

        objectName: "emptySidebar"
        x: 620
        y: 1460
        width: Theme.size.workbenchLeft
        height: 180
        sections: [{ key: "macros", title: "Macros", count: "0", addable: true, action: "addType",
                     actionKind: "macro", items: [] },
                   { key: "codeTypes", title: "Code types", count: "0", addable: false, action: "",
                     actionKind: "", items: [] },
                   { key: "code", title: "Code", count: "0", addable: true, action: "newCode",
                     actionKind: "", items: [] }]
        model: mock
    }

    BlueprintStatusChip {
        id: chip

        x: 260
        y: 900
        status: mock.compileState
        errorCount: mock.errorCount
        warningCount: mock.warningCount
    }

    BlueprintFindBar {
        id: findBar

        x: 520
        y: 900
        search: query => mock.find(query)
    }

    BlueprintFindBar {
        id: findBarWithExit

        x: 520
        y: 1300
        search: query => mock.find(query)
        exit: Transition {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: 200
            }
        }
    }

    Rectangle {
        objectName: "findBarPressBelow"

        x: 900
        y: 1250
        width: 200
        height: 100
        color: "transparent"
        property int presses: 0
        property int handlerPresses: 0
        property int taps: 0

        MouseArea {
            anchors.fill: parent
            onPressed: parent.presses += 1
        }

        TapHandler {
            onPressedChanged: if (pressed) parent.handlerPresses += 1
            onTapped: parent.taps += 1
        }
    }

    Rectangle {
        objectName: "findBarExitPressBelow"

        x: 900
        y: 1640
        width: 200
        height: 100
        color: "transparent"
        property int presses: 0
        property int handlerPresses: 0
        property int taps: 0

        MouseArea {
            anchors.fill: parent
            onPressed: parent.presses += 1
        }

        TapHandler {
            onPressedChanged: if (pressed) parent.handlerPresses += 1
            onTapped: parent.taps += 1
        }
    }

    BlueprintResults {
        id: results
    }

    BlueprintReferences {
        id: referencesPanel

        x: 0
        y: 1500
        width: 600
        height: 280
        visible: true
        references: ({ open: true, mode: "text", scope: "profile", query: "hold", name: "hold", count: 1,
                       rows: [{ file: "library.gsbp", fileName: "library.gsbp", page: "g1",
                                pageTitle: "Other Graph", node: "n1", title: "等待", detail: "hold the key",
                                here: false }] })
    }

    SignalSpy {
        id: searches

        target: referencesPanel
        signalName: "textSearched"
    }

    SignalSpy {
        id: referenceRows

        target: referencesPanel
        signalName: "rowChosen"
    }

    SignalSpy {
        id: activations

        target: sidebar
        signalName: "itemActivated"
    }

    SignalSpy {
        id: sidebarDeletes

        target: sidebar
        signalName: "deleteRequested"
    }

    SignalSpy {
        id: itemContexts

        target: sidebar
        signalName: "itemContextRequested"
    }

    SignalSpy {
        id: adds

        target: sidebar
        signalName: "addClicked"
    }

    SignalSpy {
        id: emptyAdds

        target: emptySidebar
        signalName: "addClicked"
    }

    SignalSpy {
        id: drops

        target: canvas
        signalName: "dropped"
    }

    SignalSpy {
        id: chosenPages

        target: pages
        signalName: "pageChosen"
    }

    SignalSpy {
        id: chosenCrumbs

        target: pages
        signalName: "crumbChosen"
    }

    SignalSpy {
        id: renamedPages

        target: renameTabs
        signalName: "pageRenamed"
    }

    SignalSpy {
        id: switchedRenames

        target: switchingTabs
        signalName: "pageRenamed"
    }

    SignalSpy {
        id: edits

        target: details
        signalName: "fieldEdited"
    }

    SignalSpy {
        id: savedVariables

        target: variableEditor
        signalName: "saved"
    }

    SignalSpy {
        id: chosenResults

        target: results
        signalName: "nodeChosen"
    }

    SignalSpy {
        id: chosenFinds

        target: findBar
        signalName: "nodeChosen"
    }

    SignalSpy {
        id: closedFinds

        target: findBar
        signalName: "closed"
    }

    SignalSpy {
        id: newFiles

        target: modelSidebar
        signalName: "newRequested"
    }

    TestCase {
        name: "BlueprintPanels"
        when: windowShown

        function test_r10_aCalledMacroIsAnActionBlockNotAPlainBlock() {
            compare(BlueprintLook.kindName("macro"), "Action")
            compare(BlueprintLook.kindName("event"), "Event")
            compare(BlueprintLook.kindName("no such kind"), "Block")
        }

        function init() {
            failOnWarning(/.?/)
            root.deletedPageKeys = []
            sidebar.collapsed = {}
            sidebar.expanded = {}
            modelSidebar.collapsed = {}
            modelSidebar.expanded = {}
            emptySidebar.collapsed = {}
            emptySidebar.expanded = {}
            renameTabs.renaming = ""
            renameTabs.history = historyProbe
            renameTabs.deletePage = key => {
                root.deletedPageKeys.push(key)
                return ""
            }
            renameTabs.undoDelete = null
            findChild(renameTabs, "bpPageDeletedNotice").close()
            switchingTabs.renaming = ""
            switchingTabs.shownPage = "s1"
            switchingTabs.shownPages = [{ key: "s1", title: "Events", icon: "workflow", kind: "events" },
                                        { key: "s2", title: "Battle", icon: "workflow", kind: "events" }]
            mock.page = ""
            mock.selection = ["fHold"]
            mock.results = []
            mock.compileState = "ok"
            mock.variablesMade = 0
            mock.typesMade = []
            details.details = mock.details
            const field = findChild(findBar, "bpFindField")
            if (field !== null)
                field.text = ""
            const exitField = findChild(findBarWithExit, "bpFindField")
            if (exitField !== null)
                exitField.text = ""
            findBar.close()
            findBarWithExit.close()
            tryVerify(() => !findBarWithExit.visible, 2000)
            results.close()
            for (const spy of [activations, adds, emptyAdds, drops, chosenPages, chosenCrumbs, edits, savedVariables,
                               chosenResults, chosenFinds, closedFinds, newFiles, renamedPages, switchedRenames,
                               sidebarDeletes, itemContexts])
                spy.clear()
            waitForPolish(sidebar)
        }

        function argsOf(spy, index) {
            return Array.prototype.slice.call(spy.signalArguments[index])
        }

        function test_R12_anEmptySectionKeepsItsHeaderAndAddButton() {
            const head = findChild(emptySidebar, "bpSection_macros")
            verify(head !== null)
            verify(head.visible)
            const add = findChild(emptySidebar, "bpAdd_macros")
            verify(add !== null)
            verify(add.visible)
            mouseClick(add)
            compare(mock.typesMade.length, 1)
            compare(mock.typesMade[0].kind, "macro")
            verify(!findChild(emptySidebar, "bpAdd_codeTypes").visible)
            const codeAdd = findChild(emptySidebar, "bpAdd_code")
            verify(codeAdd !== null)
            verify(codeAdd.visible)
            mouseClick(codeAdd)
            compare(emptyAdds.count, 1)
            compare(emptyAdds.signalArguments[0][0], "code")
        }

        function test_sectionsCollapseAndAdd() {
            verify(findChild(sidebar, "bpItem_controls_control:fire") !== null)
            mouseClick(findChild(sidebar, "bpSection_controls"), Theme.space.x3, Theme.size.bpSection / 2)
            tryVerify(() => findChild(sidebar, "bpItem_controls_control:fire") === null)
            mouseClick(findChild(sidebar, "bpSection_controls"), Theme.space.x3, Theme.size.bpSection / 2)
            tryVerify(() => findChild(sidebar, "bpItem_controls_control:fire") !== null)
            mouseClick(findChild(sidebar, "bpAdd_vars"))
            compare(adds.count, 1)
            compare(adds.signalArguments[0][0], "vars")
        }

        function test_aSidebarRowIsRenamedInPlace() {
            const item = { section: "controls", item: "control:fire", member: "", title: "Fire" }
            const renamed = []
            const listen = (what, name) => renamed.push([what.item, name])
            sidebar.renameRequested.connect(listen)
            sidebar.startRename(item)
            const field = findChild(sidebar, "bpRename_controls_control:fire")
            verify(field !== null)
            tryVerify(() => field.visible && field.activeFocus)
            verify(field.text !== "")
            field.selectAll()
            keyClick(Qt.Key_S)
            keyClick(Qt.Key_Return)
            tryVerify(() => !field.visible)
            compare(renamed.length, 1)
            compare(renamed[0], ["control:fire", "s"])
            sidebar.startRename(item)
            tryVerify(() => field.visible && field.activeFocus)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !field.visible)
            compare(renamed.length, 1)
            sidebar.canRename = what => false
            sidebar.startRename(item)
            compare(sidebar.renaming, "")
            sidebar.canRename = null
            sidebar.renameRequested.disconnect(listen)
        }

        function test_r10_deleteOnTheSelectedSidebarRowAsksTheView() {
            const row = findChild(sidebar, "bpItem_graphs_page:g1")
            verify(row !== null)
            mouseClick(row, row.width / 2, row.height / 2)
            verify(sidebar.activeFocus)
            keyClick(Qt.Key_Delete)
            compare(sidebarDeletes.count, 1)
            compare(sidebarDeletes.signalArguments[0][0].item, "page:g1")
        }

        function test_R12_theSidebarContextMenuWaitsForTheRelease() {
            const row = findChild(sidebar, "bpItem_graphs_page:g1")
            verify(row !== null)
            mousePress(row, row.width / 2, row.height / 2, Qt.RightButton)
            compare(itemContexts.count, 0)
            mouseRelease(row, row.width / 2, row.height / 2, Qt.RightButton)
            compare(itemContexts.count, 1)
            compare(itemContexts.signalArguments[0][0].item, "page:g1")
        }

        function test_R12_aSidebarRightDragDoesNotOpenTheMenu() {
            const row = findChild(sidebar, "bpItem_graphs_page:g1")
            verify(row !== null)
            mousePress(row, row.width / 2, row.height / 2, Qt.RightButton)
            mouseMove(row, row.width / 2 + 30, row.height / 2 + 5, -1, Qt.RightButton)
            mouseRelease(row, row.width / 2 + 30, row.height / 2 + 5, Qt.RightButton)
            compare(itemContexts.count, 0)
        }

        function test_membersShowAndActivate() {
            verify(findChild(sidebar, "bpMember_controls_control:aim_held") === null)
            sidebar.collapsed = { graphs: true, functions: true, vars: true, events: true, dispatchers: true,
                                  structs: true }
            sidebar.expanded = { "controls/control:aim": true }
            const member = findChild(sidebar, "bpMember_controls_control:aim_held")
            verify(member !== null)
            wait(0)
            waitForPolish(member.parent)
            mouseClick(member, member.width / 2, member.height / 2)
            compare(activations.count, 1)
            compare(activations.signalArguments[0][0].section, "controls")
            compare(activations.signalArguments[0][0].item, "control:aim")
            compare(activations.signalArguments[0][0].member, "held")
        }

        function test_draggingAnItemOntoTheCanvasDrops() {
            const item = findChild(sidebar, "bpItem_controls_control:fire")
            const from = item.mapToItem(root, item.width / 2, item.height / 2)
            const to = canvas.mapToItem(root, 500, 560)
            mousePress(root, from.x, from.y)
            for (let step = 1; step <= 8; ++step)
                mouseMove(root, from.x + (to.x - from.x) * step / 8, from.y + (to.y - from.y) * step / 8, -1,
                          Qt.LeftButton)
            mouseRelease(root, to.x, to.y)
            compare(drops.count, 1)
            compare(drops.signalArguments[0][0].section, "controls")
            compare(drops.signalArguments[0][0].item, "control:fire")
            compare(drops.signalArguments[0][0].member, "")
            fuzzyCompare(drops.signalArguments[0][1], 500, 1)
            fuzzyCompare(drops.signalArguments[0][2], 560, 1)
        }

        function test_pagesAndCrumbsAsk() {
            const crumbs = pages.crumbs
            verify(findChild(pages, "bpCrumbs").visible)
            verify(!findChild(pages, "bpPageTabs").visible)
            mouseClick(findChild(pages, "bpCrumb_1"))
            compare(chosenCrumbs.count, 1)
            compare(chosenCrumbs.signalArguments[0][0], "fn:run")
            mouseClick(findChild(pages, "bpCrumb_2"))
            compare(chosenCrumbs.count, 1)
            pages.crumbs = []
            verify(!findChild(pages, "bpCrumbs").visible)
            const strip = findChild(pages, "bpPageTabs")
            tryVerify(() => strip.visible && findChild(strip, "bpPage_fn:combo") !== null)
            const tab = findChild(strip, "bpPage_fn:combo")
            waitForItemPolished(strip)
            mouseClick(tab)
            compare(chosenPages.count, 1)
            compare(chosenPages.signalArguments[0][0], "fn:combo")
            pages.crumbs = crumbs
        }

        function test_r10_anEventTabMenuRenamesAndDeletes() {
            const tab = findChild(renameTabs, "bpPage_g2")
            verify(tab !== null)
            mouseClick(tab, tab.width / 2, tab.height / 2, Qt.RightButton)
            const menu = findChild(renameTabs, "bpPageMenu")
            verify(menu !== null)
            tryVerify(() => menu.opened, 5000, "menu opened")
            waitForPolish(menu.contentItem)
            verify(findChild(menu.contentItem, "bpPageMenuRename") !== null)
            const remove = findChild(menu.contentItem, "bpPageMenuDelete")
            verify(remove !== null)
            mouseClick(remove)
            compare(root.deletedPageKeys.length, 1)
            compare(root.deletedPageKeys[0], "g2")
            tryVerify(() => !menu.visible, 5000, "menu gone")
        }

        function test_r10_anEventTabRenamesInPlaceOnADoubleClick() {
            const tab = findChild(renameTabs, "bpPage_g1")
            verify(tab !== null)
            mouseDoubleClickSequence(tab, tab.width / 2, tab.height / 2)
            const field = findChild(renameTabs, "bpPageRename")
            verify(field !== null)
            tryVerify(() => field.visible && field.activeFocus)
            field.text = "Arena"
            keyClick(Qt.Key_Return)
            tryVerify(() => !field.visible)
            compare(renamedPages.count, 1)
            compare(renamedPages.signalArguments[0][0], "g1")
            compare(renamedPages.signalArguments[0][1], "Arena")
        }

        function test_r10_theTabMenuStartsARenameAndEscapeCancelsIt() {
            const tab = findChild(renameTabs, "bpPage_g1")
            verify(tab !== null)
            mouseClick(tab, tab.width / 2, tab.height / 2, Qt.RightButton)
            const menu = findChild(renameTabs, "bpPageMenu")
            tryVerify(() => menu.opened, 5000, "menu opened")
            waitForPolish(menu.contentItem)
            mouseClick(findChild(menu.contentItem, "bpPageMenuRename"))
            const field = findChild(renameTabs, "bpPageRename")
            tryVerify(() => field.visible && field.activeFocus)
            field.text = "Nope"
            keyClick(Qt.Key_Escape)
            tryVerify(() => !field.visible)
            compare(renamedPages.count, 0)
        }

        function test_R11_theTabRenameSurvivesThePagesBeingReplaced() {
            const field = findChild(renameTabs, "bpPageRename")
            verify(field !== null)
            renameTabs.startRename(renameTabs.pages[0])
            tryVerify(() => field.visible && field.activeFocus)
            field.text = "Kept"
            renameTabs.pages = [{ key: "fresh", title: "Events", icon: "workflow", kind: "events" }]
                .concat(renameTabs.pages.slice(1))
            wait(0)
            verify(field.visible)
            compare(field.text, "Kept")
            renameTabs.pages = [{ key: "g1", title: "Events", icon: "workflow", kind: "events" },
                                { key: "g2", title: "Battle", icon: "workflow", kind: "events" },
                                { key: "m1", title: "Idle", icon: "workflow", kind: "machine" }]
            keyClick(Qt.Key_Return)
            tryVerify(() => !field.visible)
            compare(renamedPages.signalArguments[renamedPages.count - 1][1], "Kept")
        }

        function test_r10_theSidebarOffersAndActivatesAnOverridePage() {
            const row = findChild(sidebar, "bpItem_functions_override:strength")
            verify(row !== null)
            compare(row.Accessible.name, "strength")
            mouseClick(row, row.width / 2, row.height / 2)
            compare(activations.count, 1)
            compare(activations.signalArguments[0][0].section, "functions")
            compare(activations.signalArguments[0][0].item, "override:strength")
        }

        function test_r10_aPageTabRenamesAfterAnotherPageWasChosen() {
            const tab = findChild(switchingTabs, "bpPage_s2")
            verify(tab !== null)
            mouseDoubleClickSequence(tab, tab.width / 2, tab.height / 2)
            const field = findChild(switchingTabs, "bpPageRename")
            verify(field !== null)
            tryVerify(() => field.visible && field.activeFocus)
            field.text = "Arena"
            keyClick(Qt.Key_Return)
            tryVerify(() => !field.visible)
            compare(switchedRenames.count, 1)
            compare(switchedRenames.signalArguments[0][0], "s2")
            compare(switchedRenames.signalArguments[0][1], "Arena")
        }

        function test_r10_showingTheFindBarFocusesItsField() {
            const field = findChild(findBar, "bpFindField")
            findBar.open()
            tryVerify(() => findBar.visible)
            tryVerify(() => field.activeFocus)
            findBar.close()
            tryVerify(() => !findBar.visible)
        }

        function test_r10_otherPageTabsAreOnlyOpened() {
            const tab = findChild(renameTabs, "bpPage_m1")
            verify(tab !== null)
            mouseClick(tab, tab.width / 2, tab.height / 2, Qt.RightButton)
            const menu = findChild(renameTabs, "bpPageMenu")
            verify(menu !== null)
            verify(!menu.opened)
            renameTabs.startRename(renameTabs.pages[2])
            compare(renameTabs.renaming, "")
        }

        function test_r10_aFocusedEventTabTakesF2AndDelete() {
            renameTabs.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => renameTabs.activeFocus)
            keyClick(Qt.Key_F2)
            const field = findChild(renameTabs, "bpPageRename")
            tryVerify(() => field.visible && field.activeFocus)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !field.visible)
            compare(renamedPages.count, 0)
            renameTabs.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Delete)
            compare(root.deletedPageKeys.length, 1)
            compare(root.deletedPageKeys[0], "g1")
            renameTabs.current = "m1"
            keyClick(Qt.Key_Delete)
            keyClick(Qt.Key_F2)
            compare(root.deletedPageKeys.length, 1)
            compare(renameTabs.renaming, "")
        }

        function test_R12_deletingAPageFromTheTabStripOffersUndo() {
            const asked = []
            let undos = 0
            renameTabs.deletePage = key => {
                asked.push(key)
                return ""
            }
            renameTabs.undoDelete = () => ++undos
            renameTabs.current = "g1"
            renameTabs.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => renameTabs.activeFocus)
            keyClick(Qt.Key_Delete)
            compare(asked.length, 1)
            compare(asked[0], "g1")
            const notice = findChild(renameTabs, "bpPageDeletedNotice")
            verify(notice !== null)
            tryVerify(() => notice.visible)
            compare(notice.text, "Deleted the page “Events”")
            const undo = findChild(notice, "action")
            verify(undo !== null)
            waitForPolish(notice.contentItem)
            mouseClick(undo, undo.width / 2, undo.height / 2)
            compare(undos, 1)
            tryVerify(() => !notice.visible)
        }

        function test_R12_theDeleteNoticeIsGoneOnceAnotherEditFollows() {
            const asked = []
            renameTabs.deletePage = key => {
                asked.push(key)
                historyProbe.historyChanged()
                return ""
            }
            renameTabs.current = "g1"
            renameTabs.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => renameTabs.activeFocus)
            keyClick(Qt.Key_Delete)
            compare(asked.length, 1)
            const notice = findChild(renameTabs, "bpPageDeletedNotice")
            verify(notice !== null)
            tryVerify(() => notice.visible)
            historyProbe.historyChanged()
            tryVerify(() => !notice.visible)
        }

        function test_R12_thePageTabStripIsOneTabStopWithArrowKeys() {
            compare(switchingTabs.shownPage, "s1")
            switchingTabs.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => switchingTabs.activeFocus)
            keyClick(Qt.Key_Right)
            tryVerify(() => switchingTabs.shownPage === "s2")
            keyClick(Qt.Key_Right)
            tryVerify(() => switchingTabs.shownPage === "s1")
            keyClick(Qt.Key_Home)
            tryVerify(() => switchingTabs.shownPage === "s1")
            keyClick(Qt.Key_End)
            tryVerify(() => switchingTabs.shownPage === "s2")
            keyClick(Qt.Key_Left)
            tryVerify(() => switchingTabs.shownPage === "s1")
            const first = findChild(switchingTabs, "bpPage_s1")
            const second = findChild(switchingTabs, "bpPage_s2")
            verify(first.focusPolicy === Qt.NoFocus)
            verify(second.focusPolicy === Qt.NoFocus)
            verify(switchingTabs.activeFocusOnTab === true)
        }

        function test_R12_theSidebarTreeWalksWithTheKeyboard() {
            sidebar.currentItem = null
            sidebar.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => sidebar.activeFocus)
            keyClick(Qt.Key_Down)
            verify(sidebar.currentItem !== null)
            compare(sidebar.currentItem.section, "graphs")
            compare(sidebar.currentItem.item, "")
            compare(sidebar.currentItem.member, "")
            const header = findChild(sidebar, "bpSection_graphs")
            verify(Qt.colorEqual(header.children[0].color, Theme.colors.stateSelected))
            keyClick(Qt.Key_Return)
            tryVerify(() => sidebar.collapsed.graphs === true)
            verify(findChild(sidebar, "bpItem_graphs_page:g1") === null)
            keyClick(Qt.Key_Right)
            tryVerify(() => sidebar.collapsed.graphs === false)
            verify(findChild(sidebar, "bpItem_graphs_page:g1") !== null)
            keyClick(Qt.Key_Down)
            compare(sidebar.currentItem.item, "page:g1")
            keyClick(Qt.Key_Space)
            compare(activations.count, 1)
            compare(activations.signalArguments[0][0].section, "graphs")
            compare(activations.signalArguments[0][0].item, "page:g1")
            compare(activations.signalArguments[0][0].place, "page:g1")
            keyClick(Qt.Key_F2)
            const field = findChild(sidebar, "bpRename_graphs_page:g1")
            tryVerify(() => field.visible && field.activeFocus)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !field.visible)
            keyClick(Qt.Key_Delete)
            compare(sidebarDeletes.count, 1)
            compare(sidebarDeletes.signalArguments[0][0].item, "page:g1")
        }

        function test_R12_theSidebarTreeReachesMembersWithTheKeyboard() {
            sidebar.collapsed = { graphs: true, functions: true, vars: true, events: true, dispatchers: true,
                                  structs: true, code: true }
            sidebar.expanded = {}
            sidebar.currentItem = { section: "controls", item: "control:fire", member: "" }
            sidebar.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => sidebar.activeFocus)
            verify(findChild(sidebar, "bpMember_controls_control:fire_press") === null)
            keyClick(Qt.Key_Right)
            tryVerify(() => findChild(sidebar, "bpMember_controls_control:fire_press") !== null)
            keyClick(Qt.Key_Down)
            compare(sidebar.currentItem.member, "key")
            keyClick(Qt.Key_Down)
            compare(sidebar.currentItem.member, "press")
            const memberRow = findChild(sidebar, "bpMember_controls_control:fire_press")
            verify(Qt.colorEqual(memberRow.children[0].color, Theme.colors.stateSelected))
            keyClick(Qt.Key_Return)
            compare(activations.count, 1)
            compare(activations.signalArguments[0][0].member, "press")
            compare(activations.signalArguments[0][0].place, "call.control:fire:press")
            keyClick(Qt.Key_Left)
            verify(findChild(sidebar, "bpMember_controls_control:fire_press") !== null)
            keyClick(Qt.Key_Up)
            compare(sidebar.currentItem.member, "key")
            keyClick(Qt.Key_Up)
            compare(sidebar.currentItem.item, "control:fire")
            compare(sidebar.currentItem.member, "")
            keyClick(Qt.Key_Left)
            tryVerify(() => findChild(sidebar, "bpMember_controls_control:fire_press") === null)
            compare(sidebar.expanded["controls/control:fire"], false)
        }

        function test_r10_aTextFieldCommitsWhenEnterIsPressed() {
            details.details = {
                icon: "", tone: "", title: "打印文字", subtitle: "", code: "", codeLine: 0,
                groups: [{ title: "", fields: [{ name: "text", label: "文字", kind: "text", value: "", caption: "",
                                                 info: "", unit: "", choices: [], items: [], entries: [] }] }]
            }
            wait(0)
            const field = findChild(details, "bpFieldText_text")
            verify(field !== null)
            field.text = "unused"
            field.forceActiveFocus()
            tryVerify(() => field.activeFocus)
            keyClick(Qt.Key_Return)
            compare(edits.count, 1)
            compare(argsOf(edits, 0), ["text", "unused"])
        }

        function typeText(text) {
            for (const character of text)
                keyClick(character)
        }

        function test_R11_aRefusedTextFieldCommitsAgainAfterTheModelExplains() {
            details.details = {
                icon: "", tone: "", title: "打印文字", subtitle: "", code: "", codeLine: 0,
                groups: [{ title: "", fields: [{ name: "text", label: "文字", kind: "text", value: "old", caption: "",
                                                 info: "", unit: "", choices: [], items: [], entries: [] }] }]
            }
            wait(0)
            const field = findChild(details, "bpFieldText_text")
            verify(field !== null)
            compare(field.text, "old")
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            typeText("first")
            keyClick(Qt.Key_Return)
            compare(edits.count, 1)
            compare(argsOf(edits, 0), ["text", "first"])
            details.problemField = "text"
            details.problemText = "This text is not allowed"
            compare(field.text, "old")
            field.selectAll()
            typeText("second")
            keyClick(Qt.Key_Return)
            compare(edits.count, 2)
            compare(argsOf(edits, 1), ["text", "second"])
            details.problemField = ""
            details.problemText = ""
        }

        function test_R11_aRefusedParameterNameGoesBackToTheModelValue() {
            details.details = {
                icon: "", tone: "", title: "连招", subtitle: "函数", code: "", codeLine: 0,
                groups: [{ title: "", fields: [{
                    name: "inputs", label: "输入", kind: "params", caption: "", info: "", unit: "",
                    choices: [], items: [], entries: [],
                    value: [{ id: "p1", name: "count", type: "int", base: "int", container: "" }],
                    types: [{ value: "int", text: "整数" }],
                    containers: [{ value: "", text: "一个" }],
                    defaults: true, allowExec: false, newName: "NewParam"
                }] }]
            }
            wait(0)
            const nameField = findChild(details, "bpParamName_inputs_0")
            verify(nameField !== null)
            compare(nameField.text, "count")
            nameField.forceActiveFocus(Qt.TabFocusReason)
            nameField.selectAll()
            typeText("used")
            keyClick(Qt.Key_Return)
            compare(edits.count, 1)
            compare(argsOf(edits, 0)[1][0].name, "used")
            details.problemField = "inputs"
            details.problemText = "This name is already used"
            compare(nameField.text, "count")
            details.problemField = ""
            details.problemText = ""
        }

        function test_detailsEditFields() {
            compare(findChild(details, "bpDetailsTitle").text, "按键事件")
            const segments = findChild(details, "bpFieldSegments_when")
            verify(segments !== null)
            compare(segments.currentIndex, 3)
            waitForPolish(segments.contentItem.children[1])
            mouseClick(segments, Theme.space.md, segments.height / 2)
            compare(edits.count, 1)
            compare(argsOf(edits, 0), ["when", "press"])
            const toggle = findChild(details, "bpFieldSwitch_enabled")
            mouseClick(toggle)
            compare(edits.count, 2)
            compare(argsOf(edits, 1), ["enabled", false])
            compare(findChild(details, "bpDetailsCode"), null)
            compare(findChild(details, "bpJumpToCode"), null)
        }

        function test_theDetailsPanelShowsAScrollBarAndNamesItsGroups() {
            details.details = {
                icon: "", tone: "", title: "连招", subtitle: "", code: "", codeLine: 0,
                groups: [{ title: "Inputs", fields: [] }]
            }
            const bar = findChild(details, "bpDetailsScroll")
            verify(bar !== null)
            tryVerify(() => !bar.visible)
            const heading = findChild(details, "bpDetailsGroup_0")
            verify(heading !== null)
            compare(heading.text, "Inputs")
            compare(heading.Accessible.name, "Inputs")
            const fields = []
            for (let index = 0; index < 40; ++index) {
                fields.push({ name: "f" + index, label: "F" + index, kind: "text", value: "", caption: "",
                              info: "", unit: "", choices: [], items: [], entries: [] })
            }
            details.details = {
                icon: "", tone: "", title: "连招", subtitle: "", code: "", codeLine: 0,
                groups: [{ title: "Inputs", fields: fields }]
            }
            tryVerify(() => bar.visible)
            verify(bar.height > 0)
            verify(bar.width < details.width)
        }

        function test_theParameterButtonsSayWhichListTheyAddTo() {
            const add = (name, label) => ({ name: name, label: label, kind: "params", caption: "", info: "", unit: "",
                                            choices: [], items: [], entries: [],
                                            value: [], types: [{ value: "bool", text: "开关" }],
                                            containers: [{ value: "", text: "一个" }],
                                            defaults: true, allowExec: false, newName: "NewParam" })
            details.details = {
                icon: "", tone: "", title: "连招", subtitle: "", code: "", codeLine: 0,
                groups: [{ title: "", fields: [add("inputs", "输入"), add("outputs", "输出"), add("locals", "局部")] }]
            }
            compare(findChild(details, "bpParamAdd_inputs").text, "Add an input")
            compare(findChild(details, "bpParamAdd_outputs").text, "Add an output")
            compare(findChild(details, "bpParamAdd_locals").text, "Add a local variable")
            compare(findChild(details, "bpParamAdd_inputs").Accessible.name, "Add an input")
        }

        function test_fieldExplanationsWaitForTheQuestionMark() {
            details.details = mock.details
            const enabled = findChild(details, "bpFieldInfo_enabled")
            verify(enabled !== null)
            compare(enabled.info, "关掉时这个事件先不响应。")
            const whenInfo = findChild(details, "bpFieldInfo_when")
            verify(whenInfo !== null)
            verify(!whenInfo.visible)
        }

        function test_unsetOptionsShowTheirDefault() {
            const field = (name, label, kind, value, unset, extra) => Object.assign({
                name: name, label: label, kind: kind, value: value, caption: "", info: "", unit: "",
                choices: [], items: [], entries: []
            }, unset ? { isDefault: true } : {}, extra ?? {})
            details.details = {
                icon: "", tone: "", title: "vision.waitFor", subtitle: "", code: "", codeLine: 0,
                groups: [{ title: "", fields: [
                    field("options.timeoutMs", "最多等", "duration", 10000, true, { unit: "秒" }),
                    field("options.intervalMs", "间隔", "duration", 3000, false, { unit: "秒" }),
                    field("options.threshold", "相似度", "number", "", true),
                    field("options.match", "比较", "choice", "grey", true,
                          { choices: [{ value: "color", text: "颜色" }, { value: "grey", text: "灰度" }] })
                ] }]
            }
            const timeout = findChild(details, "bpFieldNumber_options.timeoutMs")
            verify(timeout !== null)
            verify(timeout.automatic)
            verify(timeout.word.indexOf("10.0") >= 0)
            verify(timeout.word.indexOf("秒") >= 0)
            const interval = findChild(details, "bpFieldNumber_options.intervalMs")
            verify(interval !== null)
            verify(!interval.automatic)
            compare(interval.word, "")
            compare(interval.text, "3.0")
            const threshold = findChild(details, "bpFieldNumber_options.threshold")
            verify(threshold !== null)
            verify(threshold.automatic)
            verify(threshold.word !== "")
            verify(threshold.word.indexOf("0") < 0)
            const match = findChild(details, "bpFieldSelect_options.match")
            verify(match !== null)
            verify(match.displayText.indexOf("灰度") >= 0)
            verify(match.displayText !== "灰度")
        }

        function test_aComponentOpensItsOwnPageFromTheSidebar() {
            mock.open("")
            const item = findChild(sidebar, "bpItem_controls_control:fire")
            verify(item !== null)
            waitForPolish(item)
            mouseClick(item, item.width / 2, item.height / 2)
            compare(mock.page, "control:fire")
            const tab = findChild(componentTabs, "bpPage_control:fire")
            verify(tab !== null)
            compare(tab.Accessible.name, "开火 · F")
            compare(componentTabs.current, "control:fire")
            mouseClick(tab)
            compare(mock.page, "control:fire")
            const home = findChild(componentTabs, "bpPage_")
            verify(home !== null)
            mouseClick(home)
            compare(mock.page, "")
        }

        function test_emptyDetailsSayWhatToDo() {
            details.details = {}
            verify(!findChild(details, "bpDetailsTitle").visible || findChild(details, "bpDetailsTitle").text === "")
        }

        function test_variablesShowTheirCategory() {
            const head = findChild(sidebar, "bpCategory_vars_variable:health")
            verify(head !== null)
            verify(head.visible)
            compare(head.text, "战斗")
            const second = findChild(sidebar, "bpCategory_vars_variable:speed")
            verify(second !== null)
            verify(!second.visible)
        }

        function test_aVariableDraggedWithControlComesOutAsAGet() {
            const item = findChild(sidebar, "bpItem_vars_variable:health")
            verify(item !== null)
            const from = item.mapToItem(root, item.width / 2, item.height / 2)
            const to = canvas.mapToItem(root, 500, 560)
            mousePress(root, from.x, from.y, Qt.LeftButton, Qt.ControlModifier)
            for (let step = 1; step <= 8; ++step)
                mouseMove(root, from.x + (to.x - from.x) * step / 8, from.y + (to.y - from.y) * step / 8, -1,
                          Qt.LeftButton)
            mouseRelease(root, to.x, to.y)
            compare(drops.count, 1)
            compare(drops.signalArguments[0][0].item, "variable:health")
            compare(drops.signalArguments[0][0].mode, "get")
        }

        function test_aPlainVariableDropAsksGetOrSet() {
            const item = findChild(sidebar, "bpItem_vars_variable:speed")
            verify(item !== null)
            const from = item.mapToItem(root, item.width / 2, item.height / 2)
            const to = canvas.mapToItem(root, 500, 560)
            mousePress(root, from.x, from.y)
            for (let step = 1; step <= 8; ++step)
                mouseMove(root, from.x + (to.x - from.x) * step / 8, from.y + (to.y - from.y) * step / 8, -1,
                          Qt.LeftButton)
            mouseRelease(root, to.x, to.y)
            compare(drops.count, 0)
            const menu = findChild(canvas, "bpVarMenu")
            verify(menu !== null)
            verify(menu.visible)
            menu.close()
        }

        function test_variableEditorKeepsItsExplanationsOnDemand() {
            variableEditor.spec = {
                key: "v2", name: "目标", kind: "class", container: "single", keyKind: "text", value: "",
                category: "", description: "", keep: false, editable: false, constant: false,
                scope: "class", pageTitle: "主页", canBeEditable: true,
                types: [{ value: "integer", text: "整数" }, { value: "class", text: "类" }],
                containers: [{ value: "single", text: "一个" }],
                keyKinds: [{ value: "text", text: "文字" }]
            }
            const valueInfo = findChild(variableEditor, "bpVarValueInfo")
            verify(valueInfo !== null)
            verify(valueInfo.visible)
            compare(valueInfo.info, "Written as code, such as 0, \"text\", [] or { x: 0.5, y: 0.5 }")
            const keepInfo = findChild(variableEditor, "bpVarKeepInfo")
            verify(keepInfo !== null)
            verify(keepInfo.visible)
            compare(keepInfo.info, "Saved with the program, so it starts where it ended last time")
            const note = findChild(variableEditor, "bpVarEditableNote")
            verify(note !== null)
            verify(note.visible)
            variableEditor.kind = "int"
            verify(!note.visible)
        }

        function test_variableEditorShowsTheSpecAndSavesIt() {
            variableEditor.spec = {
                key: "", name: "目标", kind: "point", container: "list", keyKind: "text", value: "[]",
                category: "战斗", description: "要去的地方", keep: false, editable: false, constant: false,
                scope: "file", pageTitle: "主页", canBeEditable: false,
                types: [{ value: "integer", text: "整数" }, { value: "point", text: "位置" }],
                containers: [{ value: "single", text: "一个" }, { value: "list", text: "列表" }],
                keyKinds: [{ value: "text", text: "文字" }, { value: "number", text: "数字" }]
            }
            compare(findChild(variableEditor, "bpVarName").text, "目标")
            compare(findChild(variableEditor, "bpVarValue").text, "[]")
            compare(findChild(variableEditor, "bpVarCategory").text, "战斗")
            const nameField = findChild(variableEditor, "bpVarName")
            nameField.text = "路标"
            nameField.textEdited()
            mouseClick(findChild(variableEditor, "bpVarSave"))
            compare(savedVariables.count, 1)
            const spec = savedVariables.signalArguments[0][0]
            compare(spec.name, "路标")
            compare(spec.kind, "point")
            compare(spec.container, "list")
            compare(spec.category, "战斗")
            compare(spec.description, "要去的地方")
        }

        function test_r10_aVariableNeedsANameBeforeItCanBeSaved() {
            variableEditor.spec = {
                key: "", name: "", kind: "bool", container: "single", keyKind: "text", value: "false",
                category: "", description: "", keep: false, editable: false, constant: false,
                scope: "file", pageTitle: "主页", canBeEditable: false,
                types: [{ value: "bool", text: "开关" }],
                containers: [{ value: "single", text: "一个" }],
                keyKinds: [{ value: "text", text: "文字" }]
            }
            const nameField = findChild(variableEditor, "bpVarName")
            const save = findChild(variableEditor, "bpVarSave")
            verify(nameField !== null)
            verify(save !== null)
            compare(nameField.errorText, "")
            verify(!save.enabled)
            nameField.text = "x"
            nameField.textEdited()
            nameField.text = ""
            nameField.textEdited()
            compare(nameField.errorText, "Enter a name")
            verify(!save.enabled)
            const message = findChild(nameField, "fieldError")
            verify(message !== null)
            verify(message.visible)
            compare(message.Accessible.name, "Enter a name")
            nameField.text = "目标"
            nameField.textEdited()
            compare(nameField.errorText, "")
            verify(save.enabled)
            mouseClick(save)
            compare(savedVariables.count, 1)
        }

        function test_typeEditorTakesItsTypeListFromTheModel() {
            typeEditorProbe.info = {
                types: [{ value: "bool", text: "开关" }, { value: "point", text: "位置" }],
                containers: [{ value: "", text: "一个" }, { value: "list", text: "列表" }]
            }
            compare(typeEditorProbe.typeChoices().length, 2)
            compare(typeEditorProbe.typeChoices()[0].text, "开关")
            compare(typeEditorProbe.containerChoices()[1].text, "列表")
            compare(typeEditorProbe.fieldTypeOf("point", "list"), "list<point>")
            compare(typeEditorProbe.fieldTypeOf("bool", ""), "bool")
            compare(typeEditorProbe.indexOfChoices(typeEditorProbe.containerChoices(), "list"), 1)
            typeEditorProbe.info = {}
            compare(typeEditorProbe.typeChoices()[0].value, "any")
            compare(typeEditorProbe.containerChoices()[0].value, "")
        }

        function test_aCodeTypeIsReadOnlyInTheTypeEditor() {
            typeEditorProbe.info = {
                kind: "struct", readOnly: true, name: "Loot", fields: [], types: [], containers: []
            }
            typeEditorProbe.open()
            tryVerify(() => typeEditorProbe.opened)
            compare(typeEditorProbe.readOnly, true)
            const note = findChild(typeEditorProbe, "bpTypeEditorReadOnly")
            verify(note !== null)
            tryCompare(note, "visible", true)
            const remove = findChild(typeEditorProbe, "bpTypeDelete")
            verify(remove !== null)
            compare(remove.parent.visible, false)
            typeEditorProbe.info = {
                kind: "struct", readOnly: false, name: "Target", fields: [], types: [], containers: []
            }
            compare(typeEditorProbe.readOnly, false)
            compare(note.visible, false)
            compare(remove.parent.visible, true)
            typeEditorProbe.close()
            tryVerify(() => !typeEditorProbe.visible)
            typeEditorProbe.info = {}
        }

        function test_r10_theEnumRemoveButtonFollowsARenamedOption() {
            typeEditorProbe.info = {
                kind: "enum", name: "Mode", options: ["选项", "选项2"], readOnly: false,
                fields: [], types: [], containers: [], members: [], params: [], paramField: {}, bases: []
            }
            typeEditorProbe.open()
            tryVerify(() => typeEditorProbe.opened)
            const nameField = findChild(typeEditorProbe.contentItem, "bpTypeOptionName_1")
            const remove = findChild(typeEditorProbe.contentItem, "bpTypeOptionRemove_1")
            verify(nameField !== null)
            verify(remove !== null)
            compare(remove.description, "Remove the option “选项2”")
            nameField.text = "绿"
            compare(remove.description, "Remove the option “绿”")
            typeEditorProbe.close()
            tryVerify(() => !typeEditorProbe.opened)
            typeEditorProbe.info = {}
        }

        function test_r10_theVariableTypeChooserGroupsCodeTypes() {
            variableEditor.spec = {
                key: "", name: "", kind: "bool", type: "bool", container: "single", keyKind: "text",
                value: "false", category: "", description: "", keep: false, editable: false, constant: false,
                scope: "file", pageTitle: "", canBeEditable: false,
                types: [{ value: "bool", text: "开关" }, { value: "int", text: "整数" },
                        { value: "struct:code:Score", text: "Score", code: true },
                        { value: "enum:code:Mode", text: "Mode", code: true }],
                containers: [{ value: "single", text: "一个" }],
                keyKinds: [{ value: "text", text: "文字" }]
            }
            compare(variableEditor.typeRows.length, 5)
            compare(variableEditor.typeRows[2].heading, true)
            compare(variableEditor.typeRows[2].text, "Code types")
            compare(variableEditor.typeRows[3].value, "struct:code:Score")
            compare(variableEditor.typeRowOf("enum:code:Mode"), 4)
            const popup = findChild(variableEditor, "bpVarTypePopup")
            verify(popup !== null)
            popup.open()
            tryVerify(() => popup.opened)
            let heading = null
            tryVerify(() => {
                heading = findChild(popup.contentItem, "bpVarTypeHeading")
                return heading !== null
            })
            compare(heading.Accessible.name, "Code types")
            verify(findChild(popup.contentItem, "bpVarTypeRow_struct:code:Score") !== null)
            popup.close()
            tryVerify(() => !popup.opened)
            variableEditor.spec = {}
        }

        function test_variableEditorSendsTheChosenTypeAndValue() {
            variableEditor.spec = {
                key: "", name: "", kind: "bool", type: "bool", container: "single", keyKind: "text",
                value: "false", category: "", description: "", keep: false, editable: false, constant: false,
                scope: "file", pageTitle: "主页", canBeEditable: false,
                types: [{ value: "bool", text: "开关" }, { value: "int", text: "整数" }],
                containers: [{ value: "single", text: "一个" }, { value: "list", text: "列表" }],
                keyKinds: [{ value: "text", text: "文字" }]
            }
            compare(findChild(variableEditor, "bpVarValue").text, "false")
            variableEditor.kind = "int"
            variableEditor.resetValue()
            compare(findChild(variableEditor, "bpVarValue").text, "0")
            variableEditor.value = "3"
            let spec = variableEditor.payload()
            compare(spec.kind, "int")
            compare(spec.type, "int")
            compare(spec.value, "3")
            verify(spec.default === undefined)
            variableEditor.container = "list"
            variableEditor.resetValue()
            compare(findChild(variableEditor, "bpVarValue").text, "[]")
            variableEditor.value = "[4, 5]"
            spec = variableEditor.payload()
            compare(spec.container, "list")
            compare(spec.type, "list<int>")
            compare(spec.value, "[4, 5]")
            variableEditor.value = variableEditor.loadedValue
            spec = variableEditor.payload()
            verify(spec.value === undefined)
        }

        function test_R12_aNewVariableOutsideAFunctionChoosesItsScope() {
            variableEditor.spec = {
                key: "", name: "分数", kind: "int", type: "int", container: "single", keyKind: "text",
                value: "0", category: "", description: "", keep: false, editable: false, constant: false,
                scope: "file", local: false, inClass: false, page: "主页", pageTitle: "主页", canBeEditable: true,
                scopeTitle: "作用范围",
                scopes: [{ value: "file", text: "此文件" }, { value: "global", text: "全局" }],
                types: [{ value: "int", text: "整数" }],
                containers: [{ value: "single", text: "一个" }],
                keyKinds: [{ value: "text", text: "文字" }]
            }
            const chooser = findChild(variableEditor, "bpVarScope")
            verify(chooser !== null)
            compare(chooser.parent.visible, true)
            compare(chooser.model.length, 2)
            compare(chooser.currentIndex, 0)
            compare(variableEditor.payload().scope, "file")
            chooser.select(1)
            compare(variableEditor.scope, "global")
            compare(variableEditor.payload().scope, "global")
            mouseClick(findChild(variableEditor, "bpVarSave"))
            compare(savedVariables.count, 1)
            compare(savedVariables.signalArguments[0][0].scope, "global")
            variableEditor.spec = {}
        }

        function test_R12_aFunctionVariableAndAnEditedVariableHaveNoScopeRow() {
            variableEditor.spec = {
                key: "", name: "临时", kind: "int", type: "int", container: "single", keyKind: "text",
                value: "0", category: "", description: "", keep: false, editable: false, constant: false,
                scope: "local", local: true, inClass: false, page: "攻击", pageTitle: "攻击", canBeEditable: false,
                scopeTitle: "作用范围",
                scopes: [{ value: "file", text: "此文件" }, { value: "global", text: "全局" }],
                types: [{ value: "int", text: "整数" }],
                containers: [{ value: "single", text: "一个" }],
                keyKinds: [{ value: "text", text: "文字" }]
            }
            const chooser = findChild(variableEditor, "bpVarScope")
            verify(chooser !== null)
            compare(chooser.parent.visible, false)
            variableEditor.spec = {
                key: "v1", name: "分数", kind: "int", type: "int", container: "single", keyKind: "text",
                value: "0", category: "", description: "", keep: false, editable: false, constant: false,
                scope: "file", local: false, inClass: false, page: "主页", pageTitle: "主页", canBeEditable: true,
                scopeTitle: "作用范围",
                scopes: [{ value: "file", text: "此文件" }, { value: "global", text: "全局" }],
                types: [{ value: "int", text: "整数" }],
                containers: [{ value: "single", text: "一个" }],
                keyKinds: [{ value: "text", text: "文字" }]
            }
            compare(chooser.parent.visible, false)
            variableEditor.spec = {}
        }

        function test_aVariableDragCarriesWhereToPlaceIt() {
            const item = findChild(sidebar, "bpItem_vars_variable:health")
            verify(item !== null)
            const from = item.mapToItem(root, item.width / 2, item.height / 2)
            const to = canvas.mapToItem(root, 500, 560)
            mousePress(root, from.x, from.y, Qt.LeftButton, Qt.AltModifier)
            for (let step = 1; step <= 8; ++step)
                mouseMove(root, from.x + (to.x - from.x) * step / 8, from.y + (to.y - from.y) * step / 8, -1,
                          Qt.LeftButton)
            mouseRelease(root, to.x, to.y)
            compare(drops.count, 1)
            compare(drops.signalArguments[0][0].place, "var.get:v1")
            compare(drops.signalArguments[0][0].placeSet, "var.set:v1")
            compare(drops.signalArguments[0][0].mode, "set")
        }

        function test_theCompileChipSaysWhatHappened() {
            compare(findChild(chip, "bpChipText").text, "Compiled")
            mock.results = [{ severity: "warning", code: "bp.maybeUncomputed", node: "flash",
                              title: "在画面上闪一下", text: "“位置”不一定每次都会算出" }]
            mock.compileState = "warnings"
            verify(findChild(chip, "bpChipText").text.indexOf("warning") >= 0)
            verify(findChild(chip, "bpChipText").text.indexOf("1") >= 0)
            mock.results = mock.results.concat([{ severity: "error", code: "bp.requiredPin", node: "find",
                                                   title: "找图", text: "“图片”没有接" }])
            mock.compileState = "errors"
            verify(findChild(chip, "bpChipText").text.indexOf("error") >= 0)
            verify(findChild(chip, "bpChipText").text.indexOf("1") >= 0)
        }

        function test_theResultsPanelListsAndGoesToTheNode() {
            mock.results = [
                { severity: "error", code: "bp.requiredPin", node: "find", title: "找图", text: "“图片”没有接" },
                { severity: "warning", code: "bp.maybeUncomputed", node: "flash", title: "在画面上闪一下",
                  text: "“位置”不一定每次都会算出" }
            ]
            results.results = mock.results
            results.open()
            tryVerify(() => results.opened)
            const first = findChild(results.contentItem, "bpResult_0")
            verify(first !== null)
            waitForItemPolished(first.parent)
            mouseClick(first, first.width / 2, first.height / 2)
            compare(chosenResults.count, 1)
            compare(chosenResults.signalArguments[0][0], "find")
            tryVerify(() => !results.opened)
        }

        function test_R12_theResultsPanelHighlightsOneRowAtATime() {
            mock.results = [
                { severity: "error", code: "bp.requiredPin", node: "find", title: "找图", text: "“图片”没有接" },
                { severity: "warning", code: "bp.maybeUncomputed", node: "flash", title: "在画面上闪一下",
                  text: "“位置”不一定每次都会算出" }
            ]
            results.results = mock.results
            mouseMove(root, 1, 1)
            results.open()
            tryVerify(() => results.opened)
            const first = findChild(results.contentItem, "bpResult_0")
            const second = findChild(results.contentItem, "bpResult_1")
            waitForItemPolished(first.parent)
            const lit = row => Qt.colorEqual(row.children[0].color, Theme.colors.stateSelected)
            keyClick(Qt.Key_Down)
            verify(lit(second))
            mouseMove(first, first.width / 2, first.height / 2)
            verify(lit(first))
            verify(!lit(second))
            mouseMove(results.contentItem, -10, -10)
            verify(lit(second))
            verify(!lit(first))
            results.close()
            tryVerify(() => !results.opened)
        }

        function test_theResultsPanelSaysWhenThereIsNothing() {
            results.results = []
            results.open()
            tryVerify(() => results.opened)
            const empty = findChild(results.contentItem, "bpResultsEmpty")
            verify(empty !== null)
            verify(empty.visible)
            results.close()
            tryVerify(() => !results.opened)
        }

        function test_theFindBarSearchesAndChooses() {
            findBar.open()
            tryVerify(() => findBar.visible)
            const field = findChild(findBar, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "find"
            tryVerify(() => findBar.results.length > 0)
            compare(findChild(findBar, "bpFindEmpty").visible, false)
            tryVerify(() => findChild(findBar.contentItem, "bpFindResult_0") !== null)
            const row = findChild(findBar.contentItem, "bpFindResult_0")
            verify(row !== null)
            verify(row.visible)
            keyClick(Qt.Key_Return)
            compare(chosenFinds.count, 1)
            compare(chosenFinds.signalArguments[0][0], "find")
        }

        function test_theFindBarSaysWhenNothingMatchesAndClosesOnEscape() {
            findBar.open()
            tryVerify(() => findBar.visible)
            const field = findChild(findBar, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "zzzz"
            tryVerify(() => findBar.results.length === 0)
            verify(findChild(findBar, "bpFindEmpty").visible)
            keyClick(Qt.Key_Escape)
            compare(field.text, "")
            verify(findBar.visible)
            compare(closedFinds.count, 0)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !findBar.visible)
            compare(closedFinds.count, 1)
        }

        function test_theSidebarAsksTheModelToAdd() {
            mouseClick(findChild(modelSidebar, "bpAdd_vars"))
            compare(mock.variablesMade, 1)
            compare(adds.count, 0)
            mouseClick(findChild(modelSidebar, "bpAdd_structs"))
            compare(mock.typesMade.length, 1)
            compare(mock.typesMade[0].kind, "struct")
            mouseClick(findChild(modelSidebar, "bpAdd_functions"))
            compare(mock.typesMade.length, 2)
            compare(mock.typesMade[1].kind, "function")
            mouseClick(findChild(modelSidebar, "bpAdd_events"))
            compare(mock.typesMade.length, 3)
            compare(mock.typesMade[2].kind, "event")
        }

        function test_theSidebarCanStartANewFile() {
            modelSidebar.blueprintFiles = () => [{ id: "control:fire", kind: "blueprint", path: "controls/fire.gsbp",
                                                   title: "组件蓝图：开火", detail: "controls/fire.gsbp",
                                                   icon: "pointer" }]
            const chosen = []
            const listen = path => chosen.push(path)
            modelSidebar.blueprintFileChosen.connect(listen)
            mouseClick(findChild(modelSidebar, "bpNew"))
            const menu = findChild(modelSidebar, "bpNewMenu")
            verify(menu !== null)
            tryVerify(() => menu.opened, 5000, "menu opened")
            waitForPolish(menu.contentItem)
            const blueprints = findChild(modelSidebar, "bpNewBlueprintMenu")
            verify(blueprints !== null)
            const opener = menu.itemAt(0)
            verify(opener.subMenu === blueprints)
            mouseClick(opener, opener.width / 2, opener.height / 2)
            tryVerify(() => blueprints.opened, 5000, "submenu opened")
            waitForPolish(blueprints.contentItem)
            mouseClick(findChild(blueprints.contentItem, "bpNewBlueprint_control:fire"))
            compare(chosen, ["controls/fire.gsbp"])
            modelSidebar.blueprintFileChosen.disconnect(listen)
            tryVerify(() => !menu.visible && !blueprints.visible, 5000, "menus gone")
            modelSidebar.blueprintFiles = null
        }

        function test_theSidebarNewMenuMakesALibrary() {
            const menu = findChild(modelSidebar, "bpNewMenu")
            mouseClick(findChild(modelSidebar, "bpNew"))
            tryVerify(() => menu.opened, 5000, "menu opened")
            waitForPolish(menu.contentItem)
            mouseClick(findChild(menu.contentItem, "bpNewLibrary"))
            compare(newFiles.count, 1)
            compare(newFiles.signalArguments[0][0], "library")
            tryVerify(() => !menu.visible, 5000, "menu gone")
        }

        function test_theSidebarNewMenuMakesACodeFunctionLibrary() {
            const menu = findChild(modelSidebar, "bpNewMenu")
            mouseClick(findChild(modelSidebar, "bpNew"))
            tryVerify(() => menu.opened, 5000, "menu opened")
            waitForPolish(menu.contentItem)
            const entry = findChild(menu.contentItem, "bpNewCodeLibrary")
            verify(entry !== null)
            mouseClick(entry)
            compare(newFiles.count, 1)
            compare(newFiles.signalArguments[0][0], "codeLibrary")
            tryVerify(() => !menu.visible, 5000, "menu gone")
        }

        function test_functionInputsAreAddedRenamedAndRemovedAsRows() {
            const row = (id, name, type, base, container, value) => {
                const made = { id: id, name: name, type: type, base: base, container: container }
                made["default"] = value
                return made
            }
            details.details = {
                icon: "", tone: "", title: "连招", subtitle: "函数", code: "", codeLine: 0,
                groups: [{ title: "", fields: [{
                    name: "inputs", label: "输入", kind: "params", caption: "", info: "", unit: "",
                    choices: [], items: [], entries: [],
                    value: [row("p1", "次数", "int", "int", "", 3), row("p2", "名字", "text", "text", "", "")],
                    types: [{ value: "bool", text: "开关" }, { value: "int", text: "整数" },
                            { value: "float", text: "小数" }, { value: "text", text: "文字" }],
                    containers: [{ value: "", text: "一个" }, { value: "list", text: "列表" }],
                    defaults: true, allowExec: false, newName: "NewParam"
                }] }]
            }
            const add = findChild(details, "bpParamAdd_inputs")
            verify(add !== null)
            waitForPolish(add)
            mouseClick(add, add.width / 2, add.height / 2)
            compare(edits.count, 1)
            let rows = argsOf(edits, 0)[1]
            compare(rows.length, 3)
            compare(rows[0].id, "p1")
            compare(rows[1].name, "名字")
            compare(rows[2].name, "NewParam")
            compare(rows[2].type, "bool")
            compare(rows[2].base, "bool")

            const secondAdd = findChild(details, "bpParamAdd_inputs")
            verify(secondAdd !== null)
            wait(0)
            mouseClick(secondAdd, secondAdd.width / 2, secondAdd.height / 2)
            compare(edits.count, 2)
            rows = argsOf(edits, 1)[1]
            compare(rows.length, 4)
            compare(rows[3].name, "NewParam2")

            wait(0)
            const nameField = findChild(details, "bpParamName_inputs_1")
            verify(nameField !== null)
            waitForPolish(nameField)
            nameField.text = "目标"
            nameField.editingFinished()
            compare(edits.count, 3)
            rows = argsOf(edits, 2)[1]
            compare(rows[1].name, "目标")
            compare(rows[1].id, "p2")
            compare(rows[0].name, "次数")

            wait(0)
            const more = findChild(details, "bpParamMore_inputs_1")
            verify(more !== null)
            mouseClick(more, more.width / 2, more.height / 2)
            const menu = findChild(findChild(details, "bpParam_inputs_1"), "bpParamMenu_inputs_1")
            tryVerify(() => menu.opened)
            waitForPolish(menu.contentItem)
            mouseClick(findChild(menu.contentItem, "bpParamMoveUp"))
            compare(edits.count, 4)
            rows = argsOf(edits, 3)[1]
            compare(rows[0].name, "目标")
            compare(rows[1].name, "次数")

            wait(0)
            const firstMore = findChild(details, "bpParamMore_inputs_0")
            mouseClick(firstMore, firstMore.width / 2, firstMore.height / 2)
            const firstMenu = findChild(findChild(details, "bpParam_inputs_0"), "bpParamMenu_inputs_0")
            tryVerify(() => firstMenu.opened)
            waitForPolish(firstMenu.contentItem)
            verify(!findChild(firstMenu.contentItem, "bpParamMoveUp").enabled)
            mouseClick(findChild(firstMenu.contentItem, "bpParamRemove"))
            compare(edits.count, 5)
            rows = argsOf(edits, 4)[1]
            compare(rows.length, 3)
            compare(rows[0].name, "次数")
        }

        function test_aParameterRowOpensToItsContainerAndDefault() {
            details.details = {
                icon: "", tone: "", title: "连招", subtitle: "函数", code: "", codeLine: 0,
                groups: [{ title: "", fields: [{
                    name: "outputs", label: "输出", kind: "params", caption: "", info: "", unit: "",
                    choices: [], items: [], entries: [],
                    value: [{ id: "p1", name: "开火", type: "bool", base: "bool", container: "" },
                            { id: "p2", name: "次数", type: "int", base: "int", container: "", "default": 3 }],
                    types: [{ value: "bool", text: "开关" }, { value: "int", text: "整数" }],
                    containers: [{ value: "", text: "一个" }, { value: "list", text: "列表" }],
                    defaults: true, allowExec: false, newName: "NewParam"
                }] }]
            }
            wait(0)
            compare(findChild(details, "bpParamType_outputs_1").displayText, "整数")
            verify(!findChild(details, "bpParamDefault_outputs_1").visible)
            const expand = findChild(details, "bpParamExpand_outputs_1")
            mouseClick(expand, expand.width / 2, expand.height / 2)
            tryVerify(() => findChild(details, "bpParamDefault_outputs_1").visible)
            compare(findChild(details, "bpParamDefault_outputs_1").text, "3")
            verify(!findChild(details, "bpParamDefaultSwitch_outputs_1").visible)
            const container = findChild(details, "bpParamContainer_outputs_1")
            verify(container.visible)
            container.activated(1)
            const rows = argsOf(edits, edits.count - 1)[1]
            compare(rows[1].container, "list")
            compare(rows[1].type, "list<int>")
            verify(rows[1]["default"] === undefined)
            const first = findChild(details, "bpParamExpand_outputs_0")
            mouseClick(first, first.width / 2, first.height / 2)
            tryVerify(() => findChild(details, "bpParamDefaultSwitch_outputs_0").visible)
            verify(!findChild(details, "bpParamDefault_outputs_1").visible)
        }

        function test_aJsonFieldTakesJsonAndSaysWhatIsWrong() {
            const field = (name, label, kind, value, unset, extra) => Object.assign({
                name: name, label: label, kind: kind, value: value, caption: "", info: "", unit: "",
                choices: [], items: [], entries: []
            }, unset ? { isDefault: true } : {}, extra ?? {})
            details.details = {
                icon: "", tone: "", title: "vision.find", subtitle: "", code: "", codeLine: 0,
                groups: [{ title: "", fields: [
                    field("options", "选项", "json", { threshold: 0.8 }, true, { type: "object:FindOptions" })
                ] }]
            }
            wait(0)
            const box = findChild(details, "bpField_options")
            verify(box !== null)
            const area = findChild(details, "bpFieldJsonText_options")
            verify(area !== null)
            verify(area.text.indexOf("0.8") >= 0)
            compare(findChild(details, "bpFieldJsonError_options").visible, false)

            box.commitJson('{"threshold": 0.5}')
            compare(edits.count, 1)
            compare(argsOf(edits, 0)[0], "options")
            compare(argsOf(edits, 0)[1].threshold, 0.5)

            box.commitJson("{oops")
            compare(edits.count, 1)
            const error = findChild(details, "bpFieldJsonError_options")
            verify(error.visible)
            verify(error.text !== "")

            box.commitJson("")
            compare(edits.count, 2)
            compare(argsOf(edits, 1)[1], null)

            details.problemField = "options"
            details.problemText = "“threshold” does not take this value"
            verify(error.visible)
            compare(error.text, "“threshold” does not take this value")
            details.problemField = ""
            details.problemText = ""
            verify(!error.visible)
        }

        function test_theReferencePanelSwitchesScopeAndOpensRowsFromTheKeyboard() {
            referencesPanel.references = ({ open: true, mode: "", scope: "blueprint", query: "", name: "score",
                                            count: 2,
                                            rows: [{ file: "logic.gsbp", fileName: "logic.gsbp", page: "g1",
                                                     pageTitle: "事件图表", node: "n1", title: "获取变量 score",
                                                     detail: "Get" },
                                                   { file: "logic.gsbp", fileName: "logic.gsbp", page: "f1",
                                                     pageTitle: "加分", node: "n4", title: "设置变量 score",
                                                     detail: "Set" }] })
            wait(0)
            compare(findChild(referencesPanel, "referencesTitle").text, "References to “score”")
            compare(findChild(referencesPanel, "referencesCount").text, "2 place(s)")
            verify(!findChild(referencesPanel, "referencesSearch").visible)
            const scope = findChild(referencesPanel, "referencesScope")
            verify(scope.visible)
            compare(scope.currentIndex, 0)
            const scopes = []
            const listen = whole => scopes.push(whole)
            referencesPanel.scopeChosen.connect(listen)
            scope.activated(1)
            referencesPanel.scopeChosen.disconnect(listen)
            compare(scopes, [true])
            referenceRows.clear()
            referencesPanel.focusSearch()
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(referenceRows.count, 1)
            compare(argsOf(referenceRows, 0), ["logic.gsbp", "f1", "n4"])
            referencesPanel.references = ({ open: true, mode: "text", scope: "profile", query: "hold", name: "hold",
                                            count: 1,
                                            rows: [{ file: "library.gsbp", fileName: "library.gsbp", page: "g1",
                                                     pageTitle: "Other Graph", node: "n1", title: "等待",
                                                     detail: "hold the key", here: false }] })
            referenceRows.clear()
            searches.clear()
        }

        function test_R11_aFindBarThatIsClosedAgainLeavesTheFocusAlone() {
            const field = findChild(findBar, "bpFindField")
            const other = findChild(sidebar, "bpItem_controls_control:fire")
            verify(other !== null)
            other.forceActiveFocus()
            verify(other.activeFocus)
            findBar.close()
            verify(!findBar.visible)
            verify(other.activeFocus)
            findBar.open()
            tryVerify(() => field.activeFocus)
            findBar.close()
            tryVerify(() => !findBar.visible)
            tryVerify(() => other.activeFocus)
        }

        function test_theFindBarOffersEveryBlueprintOfTheProfile() {
            findBar.open()
            tryVerify(() => findBar.visible)
            const field = findChild(findBar, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "find"
            tryVerify(() => findBar.results.length > 0)
            compare(findChild(findBar, "bpFindCount").text, findBar.results.length + " result(s)")
            const all = findChild(findBar, "bpFindAll")
            verify(all.visible)
            waitForItemPolished(all.parent.parent)
            const asked = []
            const listen = () => asked.push(true)
            findBar.allRequested.connect(listen)
            mouseClick(all, all.width / 2, all.height / 2)
            findBar.allRequested.disconnect(listen)
            compare(asked.length, 1)
            field.text = ""
            verify(!all.visible)
        }

        function test_R12_theFindBarDismissesOnOutsideClick() {
            findBar.open()
            tryVerify(() => findBar.visible)
            const field = findChild(findBar, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "find"
            tryVerify(() => findBar.results.length > 0)
            mouseClick(sidebar, Theme.space.x3, Theme.size.bpSection / 2)
            tryVerify(() => !findBar.visible)
            compare(field.text, "find")
        }

        function test_R12_theFindBarClosesOnAPressOutsideAndThePressDoesNotReachBelow() {
            const below = findChild(root, "findBarPressBelow")
            verify(below !== null)
            below.presses = 0
            below.handlerPresses = 0
            below.taps = 0
            findBar.open()
            tryVerify(() => findBar.visible)
            const field = findChild(findBar, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "find"
            tryVerify(() => findBar.results.length > 0)
            mouseClick(below, below.width / 2, below.height / 2)
            tryVerify(() => !findBar.visible)
            compare(below.presses, 0)
            compare(below.handlerPresses, 0)
            compare(below.taps, 0)
        }

        function test_R12_theFindBarWithAnExitTransitionAlsoKeepsThePressFromReachingBelow() {
            const below = findChild(root, "findBarExitPressBelow")
            verify(below !== null)
            below.presses = 0
            below.handlerPresses = 0
            below.taps = 0
            findBarWithExit.open()
            tryVerify(() => findBarWithExit.visible)
            const field = findChild(findBarWithExit, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "find"
            tryVerify(() => findBarWithExit.results.length > 0)
            mouseClick(below, below.width / 2, below.height / 2)
            tryVerify(() => !findBarWithExit.visible, 2000)
            compare(below.presses, 0)
            compare(below.handlerPresses, 0)
            compare(below.taps, 0)
        }

        function test_R12_theFindBarReopensWithTheSameWord() {
            findBar.open()
            tryVerify(() => findBar.visible)
            const field = findChild(findBar, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "find"
            tryVerify(() => findBar.results.length > 0)
            findBar.close()
            tryVerify(() => !findBar.visible)
            compare(field.text, "find")
            findBar.open()
            tryVerify(() => field.activeFocus)
            compare(field.selectedText, "find")
            tryVerify(() => findBar.results.length > 0)
        }

        function test_R12_findInAllBlueprintsIsATabbableButton() {
            findBar.open()
            tryVerify(() => findBar.visible)
            const field = findChild(findBar, "bpFindField")
            tryVerify(() => field.activeFocus)
            field.text = "find"
            tryVerify(() => findBar.results.length > 0)
            keyClick(Qt.Key_Tab)
            const all = findChild(findBar, "bpFindAll")
            tryVerify(() => all.activeFocus)
            const asked = []
            const listen = () => asked.push(true)
            findBar.allRequested.connect(listen)
            keyClick(Qt.Key_Return)
            findBar.allRequested.disconnect(listen)
            compare(asked.length, 1)
        }

        function test_theReferencePanelSearchesEveryFileAndNamesTheFile() {
            wait(0)
            compare(findChild(referencesPanel, "referencesTitle").text, "1 block(s) match hold")
            const field = findChild(referencesPanel, "referencesSearch")
            verify(field.visible)
            compare(field.text, "hold")
            field.text = "delay"
            compare(searches.count, 1)
            compare(argsOf(searches, 0)[0], "delay")
            const row = findChild(referencesPanel, "blueprintReferenceRow")
            verify(row !== null)
            mouseClick(row, row.width / 2, row.height / 2)
            compare(referenceRows.count, 1)
            compare(argsOf(referenceRows, 0), ["library.gsbp", "g1", "n1"])
        }

        function test_r10_theParentLinkNamesAndOpensTheParentClass() {
            componentTabs.parentTitle = ""
            verify(!findChild(componentTabs, "bpParentClass").visible)
            componentTabs.parentTitle = "Hold"
            const link = findChild(componentTabs, "bpParentClass")
            verify(link !== null)
            verify(link.visible)
            verify(link.text.indexOf("Hold") >= 0)
            let opened = 0
            const listen = () => ++opened
            componentTabs.parentChosen.connect(listen)
            mouseClick(link, link.width / 2, link.height / 2)
            componentTabs.parentChosen.disconnect(listen)
            compare(opened, 1)
            componentTabs.parentTitle = ""
            verify(!link.visible)
        }

        function test_r10_theReferencesPageSaysWhenNothingWasSearched() {
            const before = referencesPanel.references
            referencesPanel.references = ({ open: true, scope: "blueprint", name: "", what: "", count: 0, rows: [] })
            wait(0)
            const empty = findChild(referencesPanel, "referencesEmpty")
            verify(empty !== null)
            verify(empty.visible)
            compare(empty.text, "Select a variable or block and choose Find references")
            compare(findChild(referencesPanel, "referencesTitle").text, "")
            compare(referencesPanel.Accessible.name, "Select a variable or block and choose Find references")
            compare(findChild(referencesPanel, "referencesScope").visible, true)
            referencesPanel.references = before
            wait(0)
        }
    }
}
