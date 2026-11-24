import QtQuick
import QtTest
import GameScrcpy.App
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
            AiAssistant.service = "openai"
            AiAssistant.ready = false
            AiAssistant.windowOnTop = false
            AiAssistant.calls = []
            AiChats.conversation.calls = []
            AiChats.conversation.asking = false
            AiChats.conversation.busy = false
            AiChats.conversation.waiting = false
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
            const rows = findChildren(window.contentItem, "aiWindowRecentRow")
            compare(rows.length, 2)
            const headings = findChildren(window.contentItem, "aiWindowGroupTitle")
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
            const headings = findChildren(window.contentItem, "aiWindowGroupTitle")
            compare(headings.length, 2)
            compare(headings[0].visible, false)
            compare(headings[1].visible, true)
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
            AiChats.conversation.rows.clear()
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
            AiChats.conversation.rows.clear()
            AiChats.conversation.rows.append({
                kind: "tool", text: "", blocks: [], title: "write_profile", input: "{\n  \"profile\": \"shooter\"\n}",
                output: "", running: false, failed: false, seconds: 0, changes: "", run: {},
                decided: "", awaiting: true
            })
            AiChats.conversation.asking = true
            const panel = makePanel()
            const card = findChild(panel, "aiPermission")
            verify(card !== null)
            compare(card.visible, true)
            const title = findChild(card, "aiPermissionTitle")
            verify(title !== null)
            compare(title.text.indexOf("Write files of the profile") >= 0, true)

            AiChats.conversation.asking = false
            const allow = findChild(card, "aiAllow")
            verify(allow !== null)
            mouseClick(allow)
            compare(AiChats.conversation.calls.filter(call => call.call === "allow").length, 1)

            const refuse = findChild(card, "aiRefuse")
            verify(refuse !== null)
            mouseClick(refuse)
            compare(AiChats.conversation.calls.filter(call => call.call === "refuse").length, 1)
        }
    }
}