import QtQuick
import QtTest
import GameScrcpy.App
import "../../../src/app/qml" as Source

Item {
    id: root

    width: 900
    height: 600

    AdbConsole {
        id: windowConsole
    }

    Component {
        id: windowMaker

        Source.AdbConsoleWindow {}
    }

    TestCase {
        id: test

        name: "AdbConsoleWindow"
        when: windowShown

        property var window: null

        function reset() {
            windowConsole.serial = "A"
            windowConsole.phoneName = "Pixel 8"
            windowConsole.online = true
            windowConsole.running = false
            windowConsole.logging = false
            windowConsole.logPaused = false
            windowConsole.logProblem = ""
            windowConsole.calls = []
            windowConsole.dangerKinds = ({})
            windowConsole.entries = []
            windowConsole.minimumLevel = 0
            windowConsole.filterText = ""
            windowConsole.logLines.clear()
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
        }

        function cleanup() {
            if (test.window !== null)
                test.window.destroy()
            test.window = null
            test.reset()
        }

        function makeWindow(): var {
            test.window = windowMaker.createObject(null, { adb: windowConsole })
            verify(test.window !== null)
            waitForRendering(test.window.contentItem)
            return test.window
        }

        function outputOf(window): var {
            return findChild(window.contentItem, "adbConsoleOutputText")
        }

        function typeInto(field, text) {
            field.forceActiveFocus()
            for (const letter of text) {
                if (letter === " ")
                    keyClick(Qt.Key_Space)
                else
                    keyClick(letter)
            }
        }

        function runPlain(window, command) {
            const input = findChild(window.contentItem, "adbConsoleInput")
            verify(input !== null)
            typeInto(input, command)
            keyClick(Qt.Key_Return)
        }

        function test_R12_aCommandIsEchoedAndItsOutputIsPrinted() {
            const window = makeWindow()
            const output = outputOf(window)
            verify(output !== null)
            compare(output.length, 0)

            runPlain(window, "getprop ro.product.model")
            compare(windowConsole.calls.length, 1)
            compare(windowConsole.calls[0].call, "run")
            compare(windowConsole.calls[0].command, "getprop ro.product.model")

            windowConsole.outputAdded("command", "$ getprop ro.product.model")
            windowConsole.outputAdded("out", "Pixel 8\n\n")
            tryVerify(() => output.length > 0)
            verify(output.text.indexOf("$ getprop ro.product.model") >= 0)
            verify(output.text.indexOf("Pixel 8") >= 0)
        }

        function test_R12_aNonZeroExitCodeIsAddedAsItsOwnLine() {
            const window = makeWindow()
            const output = outputOf(window)
            windowConsole.outputAdded("command", "$ ls /nope")
            windowConsole.outputAdded("error", "ls: /nope: No such file or directory\n")
            windowConsole.outputAdded("exit", "Exit code 1")
            tryVerify(() => output.text.indexOf("Exit code 1") >= 0)
            verify(output.text.indexOf("ls: /nope: No such file or directory") >= 0)
            verify(output.text.indexOf("Exit code 1") > output.text.indexOf("No such file"))
        }

        function test_R12_aDangerousCommandAsksFirstAndRunsOnlyWhenAccepted() {
            windowConsole.dangerKinds = ({ "pm clear com.example.game": "clearData" })
            const window = makeWindow()
            runPlain(window, "pm clear com.example.game")
            verify(windowConsole.calls.length === 0)

            const dialog = findChild(window.contentItem, "adbConsoleDangerDialog")
            verify(dialog !== null)
            tryVerify(() => dialog.visible)
            const shown = findChild(dialog, "adbConsoleDangerCommand")
            verify(shown !== null)
            compare(shown.text, "pm clear com.example.game")
            const summary = findChild(dialog, "adbConsoleDangerSummary")
            verify(summary !== null)
            verify(summary.text !== "")

            const accept = findChild(dialog.footer, "accept")
            verify(accept !== null)
            waitForItemPolished(accept)
            mouseClick(accept)
            tryCompare(dialog, "visible", false)
            compare(windowConsole.calls.length, 1)
            compare(windowConsole.calls[0].call, "run")
            compare(windowConsole.calls[0].command, "pm clear com.example.game")
        }

        function test_R12_aDangerousCommandThatIsCancelledDoesNotRun() {
            windowConsole.dangerKinds = ({ "reboot": "reboot" })
            const window = makeWindow()
            runPlain(window, "reboot")
            const dialog = findChild(window.contentItem, "adbConsoleDangerDialog")
            verify(dialog !== null)
            tryVerify(() => dialog.visible)
            const reject = findChild(dialog.footer, "reject")
            verify(reject !== null)
            waitForItemPolished(reject)
            mouseClick(reject)
            tryCompare(dialog, "visible", false)
            compare(windowConsole.calls.length, 0)
        }

        function test_R12_theLogShowsTheLevelTagAndMessageAndFiltersThem() {
            windowConsole.appendLine("11-25 07:03:12.345", "V", "Alpha", "a verbose line")
            windowConsole.appendLine("11-25 07:03:12.400", "E", "Beta", "the failure")
            const window = makeWindow()
            const logTabs = findChild(window.contentItem, "adbConsoleTabs")
            verify(logTabs !== null)
            logTabs.activated(1)
            tryCompare(window, "page", "log")

            const list = findChild(window.contentItem, "adbConsoleLogList")
            verify(list !== null)
            tryCompare(list, "count", 2)
            tryVerify(() => findChild(list.contentItem, "adbConsoleLogRow") !== null)
            compare(findChild(window.contentItem, "adbConsoleCount").text, "2 lines")

            const filter = findChild(window.contentItem, "adbConsoleFilter")
            verify(filter !== null)
            filter.text = "failure"
            compare(windowConsole.calls.filter(call => call.call === "setLogFilter").length, 1)
            compare(windowConsole.calls.filter(call => call.call === "setLogFilter")[0].text, "failure")

            const level = findChild(window.contentItem, "adbConsoleLevel")
            verify(level !== null)
            level.activated(4)
            compare(windowConsole.calls.filter(call => call.call === "setLogLevel").length, 1)
            compare(windowConsole.calls.filter(call => call.call === "setLogLevel")[0].level, 4)
        }

        function test_R12_aPausedLogTakesNoNewLinesUntilItContinues() {
            windowConsole.appendLine("11-25 07:03:12.345", "I", "Tag", "the first")
            const window = makeWindow()
            findChild(window.contentItem, "adbConsoleTabs").activated(1)
            tryCompare(window, "page", "log")
            const pause = findChild(window.contentItem, "adbConsolePause")
            verify(pause !== null)
            waitForItemPolished(pause.parent)
            mouseClick(pause)
            verify(windowConsole.logging)
            waitForItemPolished(pause.parent)
            mouseClick(pause)
            compare(windowConsole.logPaused, true)
            compare(windowConsole.calls.filter(call => call.call === "setLogPaused")[0].paused, true)
            const list = findChild(window.contentItem, "adbConsoleLogList")
            tryCompare(list, "count", 1)

            waitForItemPolished(pause.parent)
            mouseClick(pause)
            compare(windowConsole.logPaused, false)
            compare(windowConsole.calls.filter(call => call.call === "setLogPaused")[1].paused, false)
            windowConsole.appendLine("11-25 07:03:13.000", "I", "Tag", "the second")
            tryCompare(list, "count", 2)
        }

        function test_R12_theLogStartsOnlyWhenTheUserAsksAndOffersARestartAfterAProblem() {
            const window = makeWindow()
            findChild(window.contentItem, "adbConsoleTabs").activated(1)
            tryCompare(window, "page", "log")
            wait(0)
            verify(!windowConsole.logging, "opening the log page started the log by itself")
            compare(windowConsole.calls.filter(call => call.call === "startLog").length, 0)
            const pause = findChild(window.contentItem, "adbConsolePause")
            compare(pause.text, "Start the log")
            windowConsole.logProblem = "The log ended with exit code 1"
            compare(pause.text, "Start the log again")
            findChild(window.contentItem, "adbConsoleTabs").activated(0)
            findChild(window.contentItem, "adbConsoleTabs").activated(1)
            verify(!windowConsole.logging, "coming back to the log page restarted it by itself")
            waitForItemPolished(pause.parent)
            mouseClick(pause)
            verify(windowConsole.logging)
        }

        function test_R12_theOutputDoesNotFollowTheEndAfterTheUserScrollsUp() {
            const window = makeWindow()
            const output = outputOf(window)
            const around = findChild(window.contentItem, "adbConsoleOutput")
            verify(around !== null)
            for (let index = 0; index < 200; ++index)
                windowConsole.outputAdded("out", "line " + index + "\n")
            verify(window.following)
            around.contentY = 0
            tryVerify(() => !window.following)
            const back = findChild(window.contentItem, "adbConsoleBackToBottom")
            verify(back !== null)
            tryVerify(() => back.visible)
            verify(output !== null)

            waitForItemPolished(back)
            mouseClick(back)
            verify(window.following)
            tryCompare(around, "atYEnd", true)
        }

        function test_R12_theOutputIsInTheTabOrderAndSelectsByKeyboard() {
            const window = makeWindow()
            const output = outputOf(window)
            windowConsole.outputAdded("out", "first line\nsecond line\n")
            tryVerify(() => output.length > 0)
            compare(output.readOnly, true)
            verify(output.activeFocusOnTab)
            const input = findChild(window.contentItem, "adbConsoleInput")
            input.forceActiveFocus()
            let steps = 0
            while (!output.activeFocus && steps < 20) {
                keyClick(Qt.Key_Tab)
                ++steps
            }
            verify(output.activeFocus)
            keyClick(Qt.Key_Right, Qt.ShiftModifier)
            verify(output.selectedText.length > 0)
        }

        function test_R12_theRunButtonBecomesStopWhileACommandRuns() {
            const window = makeWindow()
            const input = findChild(window.contentItem, "adbConsoleInput")
            typeInto(input, "sleep 100")
            const run = findChild(window.contentItem, "adbConsoleRun")
            verify(run !== null)
            tryVerify(() => run.enabled)
            windowConsole.running = true
            const stop = findChild(window.contentItem, "adbConsoleStopButton")
            tryCompare(stop, "visible", true)
            tryCompare(run, "visible", false)
            waitForItemPolished(stop)
            mouseClick(stop)
            compare(windowConsole.calls.filter(call => call.call === "stop").length, 1)
        }

        function test_R12_theInputIsGreyedAndSaysThePhoneIsGone() {
            windowConsole.online = false
            const window = makeWindow()
            const input = findChild(window.contentItem, "adbConsoleInput")
            verify(input !== null)
            compare(input.enabled, false)
            compare(input.placeholderText, "The phone is disconnected")
            verify(findChild(window.contentItem, "adbConsoleRun").enabled === false)
        }
    }
}