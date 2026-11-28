import QtQuick
import QtTest
import GameScrcpy.App
import GameScrcpy.Theme
import "../../../src/app/qml" as Source

Item {
    id: root

    width: 1000
    height: 700

    Component {
        id: windowMaker

        Source.AiWindow {}
    }

    Component {
        id: panelMaker

        Source.AiPanel {
            width: root.width
            height: root.height
        }
    }

    Component {
        id: permissionMaker

        Source.AiPermissionCard {
            width: root.width - 2 * Theme.space.lg
        }
    }

    Component {
        id: settingsMaker

        Source.AiSettings {
            width: root.width
        }
    }

    TestCase {
        id: test

        name: "AiWindow"
        when: windowShown

        property var window: null
        property var panel: null
        property var spy: null

        function reset() {
            AiChats.recent = []
            AiChats.calls = []
            AiChats.current = ""
            AiChats.windowOpen = false
            AiChats.lastContext = ({})
            AiChats.removeProblem = ""
            AiChats.clearProblem = ""
            SettingsCatalog.searching = false
            SettingsCatalog.hits = ({})
            SettingsCatalog.device = ""
            AiAssistant.service = "openai"
            AiAssistant.ready = false
            AiAssistant.windowOnTop = false
            AiAssistant.calls = []
            AiAssistant.providerMissing = false
            AiAssistant.missing = ""
            AiAssistant.missingHere = ""
            AiChats.conversation.clear()
            AiChats.conversation.calls = []
            AiChats.conversation.asking = false
            AiChats.conversation.busy = false
            AiChats.conversation.waiting = false
            AiChats.conversation.seesDevice = true
            AiChats.conversation.seesProfile = true
            AiChats.conversation.seesBlueprint = true
            AiChats.conversation.seesLogs = true
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
        }

        function cleanup() {
            if (test.window !== null)
                test.window.destroy()
            test.window = null
            if (test.panel !== null)
                test.panel.destroy()
            test.panel = null
            test.reset()
        }

        function childrenNamed(item, name) {
            const found = []
            const visit = node => {
                if (node === null || node === undefined)
                    return
                if (node.objectName === name)
                    found.push(node)
                for (const child of node.children ?? [])
                    visit(child)
            }
            visit(item)
            return found
        }

        function makeWindow(): var {
            test.window = windowMaker.createObject(null)
            verify(test.window !== null)
            waitForRendering(test.window.contentItem)
            return test.window
        }

        function makePanel(): var {
            test.panel = panelMaker.createObject(root)
            verify(test.panel !== null)
            waitForRendering(test.panel)
            return test.panel
        }

        function test_R11_theSeparateWindowListsTheConversationsInTwoGroups() {
            AiChats.recent = [
                { id: "a", title: "Today's question", updated: new Date(), today: true },
                { id: "b", title: "An older question", updated: new Date(2026, 0, 2, 9, 15), today: false }
            ]
            const window = makeWindow()
            const rows = test.childrenNamed(window.contentItem, "aiWindowRecentRow")
            compare(rows.length, 2)
            const headings = test.childrenNamed(window.contentItem, "aiWindowGroupTitle")
            compare(headings.length, 2)
            compare(headings[0].text, "Today")
            compare(headings[1].text, "Earlier")
            compare(headings[0].visible, true)
            compare(headings[1].visible, true)
        }

        function test_R11_aGroupWhoseDayIsEmptyIsNotShown() {
            AiChats.recent = [{ id: "b", title: "An older question", updated: new Date(2026, 0, 2, 9, 15),
                                today: false }]
            const window = makeWindow()
            const headings = test.childrenNamed(window.contentItem, "aiWindowGroupTitle")
            compare(headings.length, 1)
            compare(headings[0].text, "Earlier")
            compare(headings[0].visible, true)
        }

        function test_N64_searchingListsOnlyTheConversationsThatMatch() {
            AiChats.recent = [
                { id: "a", title: "Recoil profile", updated: new Date(), today: true },
                { id: "b", title: "Why the phone drops", updated: new Date(2026, 0, 2, 9, 15), today: false }
            ]
            const window = makeWindow()
            const search = findChild(window.contentItem, "aiWindowSearch")
            verify(search !== null)
            search.text = "phone"
            tryVerify(() => test.childrenNamed(window.contentItem, "aiWindowRecentRow").length === 1)
            const rows = test.childrenNamed(window.contentItem, "aiWindowRecentRow")
            compare(rows[0].modelData.id, "b")
            search.text = ""
            tryVerify(() => test.childrenNamed(window.contentItem, "aiWindowRecentRow").length === 2)
        }

        function test_R11_theSeparateWindowPinsItselfAndGoesBackToTheMainWindow() {
            const window = makeWindow()
            const pin = findChild(window.contentItem, "aiWindowPin")
            verify(pin !== null)
            compare(pin.selected, false)

            mouseClick(pin)
            compare(AiAssistant.windowOnTop, true)
            compare(AiAssistant.calls.filter(call => call.call === "windowOnTop").length, 1)

            AiChats.windowOpen = true
            const back = findChild(window.contentItem, "aiWindowBack")
            verify(back !== null)
            test.spy = Qt.createQmlObject("import QtTest; SignalSpy {}", root)
            test.spy.target = window
            test.spy.signalName = "closing"
            mouseClick(back)
            compare(test.spy.count, 1)
            compare(AiChats.windowOpen, false)
            test.spy.destroy()
            test.spy = null
        }

        function test_R11_whatTheAssistantCanSeeIsListedAndCanBeSwitchedOff() {
            AiChats.conversation.clear()
            AiChats.conversation.seesDevice = true
            AiChats.conversation.seesProfile = true
            AiChats.conversation.seesBlueprint = true
            AiChats.conversation.seesLogs = true
            AiChats.lastContext = ({ serial: "R58", phone: "Pixel", profile: "shooter", profileName: "Shooter",
                                     blueprint: "keys/F fire.gsbp" })
            const window = makeWindow()
            const sight = findChild(window.contentItem, "aiWindowSight")
            verify(sight !== null)
            verify(findChild(sight, "aiSightDevice") !== null)
            verify(findChild(sight, "aiSightProfile") !== null)
            verify(findChild(sight, "aiSightBlueprint") !== null)
            verify(findChild(sight, "aiSightLogs") !== null)

            const logs = findChild(sight, "aiSightLogs")
            const toggle = findChild(logs, "aiSightSwitch")
            verify(toggle !== null)
            mouseClick(toggle)
            compare(AiChats.conversation.seesLogs, false)
        }

        function test_R11_whatTheAssistantCannotSeeIsNotListed() {
            AiChats.conversation.seesDevice = true
            AiChats.lastContext = ({ profile: "shooter", profileName: "Shooter" })
            const window = makeWindow()
            const sight = findChild(window.contentItem, "aiWindowSight")
            verify(sight !== null)
            compare(findChild(sight, "aiSightDevice").visible, false)
            compare(findChild(sight, "aiSightProfile").visible, true)
            compare(findChild(sight, "aiSightBlueprint").visible, false)
        }

        function test_R11_aToolThatChangesSomethingAsksInTheConversation() {
            AiChats.conversation.calls = []
            const card = permissionMaker.createObject(root, { conversation: AiChats.conversation, row: 3,
                                                             tool: "write_profile",
                                                             input: "{\n  \"profile\": \"shooter\"\n}" })
            verify(card !== null)
            test.panel = card
            waitForRendering(card)
            compare(card.visible, true)
            const title = findChild(card, "aiPermissionTitle")
            verify(title !== null)
            verify(title.text.indexOf("Write files of the profile") >= 0)
            verify(findChild(card, "aiPermissionInput") !== null)

            const allow = findChild(card, "aiAllow")
            verify(allow !== null)
            mouseClick(allow)
            compare(AiChats.conversation.calls.filter(call => call.call === "allow").length, 1)
            compare(AiChats.conversation.calls.filter(call => call.call === "allow")[0].row, 3)
            compare(AiChats.conversation.calls.filter(call => call.call === "allow")[0].always, false)

            const always = findChild(card, "aiAllowAlways")
            verify(always !== null)
            mouseClick(always)
            compare(AiChats.conversation.calls.filter(call => call.call === "allow").length, 2)
            compare(AiChats.conversation.calls.filter(call => call.call === "allow")[1].always, true)

            const refuse = findChild(card, "aiRefuse")
            verify(refuse !== null)
            mouseClick(refuse)
            compare(AiChats.conversation.calls.filter(call => call.call === "refuse").length, 1)
        }

        function test_R11_theConversationShowsTheCardForTheToolThatWaits() {
            AiChats.conversation.clear()
            AiChats.conversation.append({
                kind: "tool", text: "", blocks: [], title: "write_profile", input: "{}",
                output: "", running: false, failed: false, seconds: 0, changes: "", run: {},
                decided: "", awaiting: true
            })
            const panel = makePanel()
            const card = findChild(panel, "aiPermission")
            verify(card !== null)
            compare(card.visible, true)
        }

        function test_R12_deletingAConversationThatFailsShowsTheReason() {
            AiChats.recent = [{ id: "a", title: "Kept", updated: new Date(), today: true }]
            AiChats.current = "a"
            AiChats.removeProblem = "The conversation file could not be deleted"
            const window = makeWindow()
            const row = findChild(window.contentItem, "aiWindowRecentRow")
            const remove = findChild(window.contentItem, "aiWindowRemove")
            verify(remove !== null)
            verify(!remove.visible)
            mouseMove(row, row.width / 2, row.height / 2)
            tryVerify(() => remove.visible)
            mouseClick(remove)
            compare(AiChats.calls.filter(call => call.call === "remove").length, 1)
            const notice = findChild(window, "aiWindowNotice")
            verify(notice !== null)
            tryVerify(() => notice.opened)
            compare(findChild(notice.contentItem, "message").text,
                    "The conversation file could not be deleted")
        }

        function test_R12_deletingAConversationThatWorksShowsNothing() {
            AiChats.recent = [{ id: "a", title: "Kept", updated: new Date(), today: true }]
            AiChats.current = "a"
            const window = makeWindow()
            const row = findChild(window.contentItem, "aiWindowRecentRow")
            const remove = findChild(window.contentItem, "aiWindowRemove")
            verify(remove !== null)
            mouseMove(row, row.width / 2, row.height / 2)
            tryVerify(() => remove.visible)
            mouseClick(remove)
            compare(AiChats.calls.filter(call => call.call === "remove").length, 1)
            const notice = findChild(window, "aiWindowNotice")
            verify(notice !== null)
            verify(!notice.opened)
        }

        function test_R12_aConversationRowWorksFromTheKeyboard() {
            AiChats.recent = [{ id: "a", title: "Kept", updated: new Date(), today: true },
                              { id: "b", title: "Other", updated: new Date(), today: true }]
            AiChats.current = "a"
            const window = makeWindow()
            window.requestActivate()
            tryVerify(() => window.active)
            const rows = test.childrenNamed(window.contentItem, "aiWindowRecentRow")
            const other = rows.find(row => row.modelData.id === "b")
            verify(other !== undefined)
            const remove = findChild(other, "aiWindowRemove")
            verify(!remove.visible)
            other.forceActiveFocus(Qt.TabFocusReason)
            verify(remove.visible)
            keyClick(Qt.Key_Return)
            compare(AiChats.calls.filter(call => call.call === "open" && call.id === "b").length, 1)
        }

        function test_R12_deletingAllThatFailsInTheSettingsCardShowsTheReason() {
            AiChats.recent = [{ id: "a", title: "Kept", updated: new Date(), today: true }]
            AiChats.clearProblem = "The archive of the conversation could not be deleted"
            const settings = settingsMaker.createObject(root)
            verify(settings !== null)
            test.panel = settings
            waitForItemPolished(settings)
            const clear = findChild(settings, "aiHistoryClear")
            verify(clear !== null)
            verify(clear.enabled)
            clear.clicked()
            compare(AiChats.calls.filter(call => call.call === "clearAllWithUndo").length, 1)
            const notice = findChild(settings, "aiHistoryNotice")
            verify(notice !== null)
            tryVerify(() => notice.opened)
            compare(findChild(notice.contentItem, "message").text,
                    "The archive of the conversation could not be deleted")
            AiChats.clearProblem = ""
        }

        function test_R12_deletingAllThatWorksInTheSettingsCardOffersUndo() {
            AiChats.recent = [{ id: "a", title: "Kept", updated: new Date(), today: true }]
            const settings = settingsMaker.createObject(root)
            verify(settings !== null)
            test.panel = settings
            waitForItemPolished(settings)
            const clear = findChild(settings, "aiHistoryClear")
            verify(clear !== null)
            verify(clear.enabled)
            clear.clicked()
            compare(AiChats.calls.filter(call => call.call === "clearAllWithUndo").length, 1)
            const notice = findChild(settings, "aiHistoryNotice")
            verify(notice !== null)
            verify(!notice.opened)
            const undo = findChild(settings, "aiClearedNotice")
            verify(undo !== null)
            tryVerify(() => undo.opened)
            compare(undo.actionDuration, Theme.motion.undoStay)
            undo.actionTriggered()
            compare(AiChats.calls.filter(call => call.call === "undoClearAll")[0].undo, "chats-1")
            undo.close()
        }

        function test_R12_theSetupCardSaysWhatIsMissingWithoutSendingTheUserToSettings() {
            AiChats.conversation.clear()
            AiAssistant.ready = false
            AiAssistant.missing = "Choose the AI provider in Settings > AI."
            AiAssistant.missingHere = "Choose the AI provider."
            const panel = makePanel()
            const result = findChild(panel, "aiSetupResult")
            verify(result !== null)
            tryVerify(() => result.visible)
            compare(result.text, "Choose the AI provider.")
        }

        function test_R12_theAlertThatOffersTheSettingsPageStillNamesWhereToGo() {
            AiChats.conversation.clear()
            AiAssistant.ready = false
            AiAssistant.providerMissing = true
            AiAssistant.missing = "The AI provider Example in Settings > AI is not available: it is turned off."
            AiAssistant.missingHere = "The AI provider Example is not available: it is turned off."
            AiChats.conversation.append({
                kind: "user", text: "Why does the phone drop?", blocks: [], title: "", input: "",
                output: "", running: false, failed: false, seconds: 0, changes: "", run: {},
                decided: "", awaiting: false
            })
            const panel = makePanel()
            const alert = findChild(panel, "aiSetupToContinue")
            verify(alert !== null)
            tryVerify(() => alert.visible)
            compare(alert.detail, AiAssistant.missing)
        }
    }
}
