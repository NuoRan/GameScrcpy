import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Blueprint

Item {
    id: root

    width: 1280
    height: 800

    BlueprintMock {
        id: mock
    }

    DebugBar {
        id: bar

        x: Theme.space.md
        y: Theme.space.md
    }

    DebugTimeline {
        id: timeline

        x: 0
        y: 200
        width: 1000
    }

    DebugMoment {
        id: moment

        x: 1000
        y: 0
        width: 280
        height: 800
    }

    BlueprintDebugLists {
        id: lists

        x: 300
        y: 400
        width: 300
        height: 380
        visible: true
    }

    SignalSpy {
        id: continues

        target: bar
        signalName: "continueClicked"
    }

    SignalSpy {
        id: overs

        target: bar
        signalName: "stepOverClicked"
    }

    SignalSpy {
        id: intos

        target: bar
        signalName: "stepIntoClicked"
    }

    SignalSpy {
        id: outs

        target: bar
        signalName: "stepOutClicked"
    }

    SignalSpy {
        id: stops

        target: bar
        signalName: "stopClicked"
    }

    SignalSpy {
        id: seeks

        target: timeline
        signalName: "seeked"
    }

    SignalSpy {
        id: lives

        target: timeline
        signalName: "liveClicked"
    }

    SignalSpy {
        id: saves

        target: timeline
        signalName: "saveClicked"
    }

    SignalSpy {
        id: frames

        target: moment
        signalName: "stackChosen"
    }

    SignalSpy {
        id: stopsAt

        target: lists
        signalName: "breakpointChosen"
    }

    SignalSpy {
        id: clearedStops

        target: lists
        signalName: "breakpointsCleared"
    }

    SignalSpy {
        id: watched

        target: lists
        signalName: "watchChosen"
    }

    SignalSpy {
        id: unwatched

        target: lists
        signalName: "watchRemoved"
    }

    TestCase {
        name: "BlueprintDebug"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            bar.running = true
            bar.paused = true
            bar.pausedTitle = "找图"
            bar.othersPaused = 0
            bar.shortcutsEnabled = true
            bar.problem = ""
            const data = mock.debugTimeline()
            timeline.span = data.span
            timeline.playhead = data.playhead
            timeline.live = data.live
            timeline.frames = data.frames
            timeline.steps = data.steps
            timeline.lanes = data.lanes
            const now = mock.debugMoment()
            moment.title = now.title
            moment.subtitle = now.subtitle
            moment.boxes = now.boxes
            moment.result = now.result
            moment.variables = now.variables
            moment.stack = now.stack
            lists.breakpoints = [{ position: "n2", title: "等待", pageTitle: "Event Graph", enabled: true }]
            lists.watches = [{ key: "n2.duration", node: "n2", pin: "duration", label: "多久", title: "等待",
                               value: "0.5 秒", valid: true }]
            lists.values = ({ "n2.duration": "0.5 秒" })
            lists.current = "n2"
            for (const spy of [continues, overs, intos, outs, stops, seeks, lives, saves, frames, stopsAt, clearedStops,
                               watched, unwatched])
                spy.clear()
            wait(0)
        }

        function test_theBarShowsTheStateAndTheStepButtons() {
            compare(findChild(bar, "bpDebugState").text, "Paused · 找图")
            for (const name of ["bpContinue", "bpStepOver", "bpStepInto", "bpStepOut", "bpStopTask"])
                verify(findChild(bar, name).visible, name)
            verify(!findChild(bar, "bpOthersPaused").visible)
            bar.running = true
            bar.paused = false
            compare(findChild(bar, "bpDebugState").text, "Debugging")
            verify(!findChild(bar, "bpContinue").visible)
            bar.problem = "main.ts cannot be debugged: line 2"
            compare(findChild(bar, "bpDebugState").text, "Breakpoints off")
            verify(findChild(bar, "bpDebugProblem").visible)
            compare(findChild(bar, "bpDebugProblem").text, bar.problem)
            bar.problem = ""
            verify(!findChild(bar, "bpDebugProblem").visible)
            bar.running = false
            bar.paused = false
            verify(!findChild(bar, "bpDebugState").visible)
        }

        function test_theStepButtonsAsk() {
            waitForPolish(findChild(bar, "bpContinue").parent)
            mouseClick(findChild(bar, "bpContinue"))
            mouseClick(findChild(bar, "bpStepOver"))
            mouseClick(findChild(bar, "bpStepInto"))
            mouseClick(findChild(bar, "bpStepOut"))
            mouseClick(findChild(bar, "bpStopTask"))
            compare(continues.count, 1)
            compare(overs.count, 1)
            compare(intos.count, 1)
            compare(outs.count, 1)
            compare(stops.count, 1)
        }

        function test_theDebugKeys() {
            keyClick(Qt.Key_F5)
            keyClick(Qt.Key_F10)
            keyClick(Qt.Key_F11)
            keyClick(Qt.Key_F11, Qt.ShiftModifier)
            compare(continues.count, 1)
            compare(overs.count, 1)
            compare(intos.count, 1)
            compare(outs.count, 1)
            bar.shortcutsEnabled = false
            keyClick(Qt.Key_F5)
            compare(continues.count, 1)
            bar.shortcutsEnabled = true
            bar.running = true
            bar.paused = false
            keyClick(Qt.Key_F10)
            compare(overs.count, 1)
        }

        function test_otherPausedTasksShowAChip() {
            bar.othersPaused = 2
            const chip = findChild(bar, "bpOthersPaused")
            verify(chip.visible)
            verify(chip.width > 0)
        }

        function test_theTimelineShowsThePlayheadTime() {
            compare(findChild(timeline, "bpTimelineClock").text, "00:12.40 / 00:42.10")
            verify(findChild(timeline, "bpLive").visible)
            timeline.live = true
            verify(!findChild(timeline, "bpLive").visible)
            const playhead = findChild(timeline, "bpPlayhead")
            fuzzyCompare(playhead.x + playhead.width / 2, timeline.xOf(12400), 0.5)
        }

        function test_draggingThePlayheadSeeksOncePerFrame() {
            const playhead = findChild(timeline, "bpPlayhead")
            const y = playhead.y + playhead.height / 2
            const fromX = timeline.xOf(2000)
            const toX = timeline.xOf(30000)
            mousePress(timeline, fromX, y)
            const steps = 8
            for (let step = 1; step <= steps; ++step)
                mouseMove(timeline, fromX + (toX - fromX) * step / steps, y, -1, Qt.LeftButton)
            fuzzyCompare(playhead.x + playhead.width / 2, toX, 1)
            mouseRelease(timeline, toX, y)
            verify(seeks.count >= 1)
            verify(seeks.count <= steps + 1)
            fuzzyCompare(seeks.signalArguments[seeks.count - 1][0], 30000, 50)
            const count = seeks.count
            wait(50)
            compare(seeks.count, count)
        }

        function test_theTimelineButtonsAsk() {
            waitForPolish(findChild(timeline, "bpLive").parent)
            mouseClick(findChild(timeline, "bpLive"))
            mouseClick(findChild(timeline, "bpSaveSegment"))
            compare(lives.count, 1)
            compare(saves.count, 1)
        }

        function test_severalLanesGetARowEach() {
            compare(timeline.rows.length, 2)
            timeline.lanes = []
            compare(timeline.rows.length, 1)
        }

        function test_theMomentShowsThePictureVariablesAndStack() {
            compare(findChild(moment, "bpMomentTitle").text, "此刻 · 00:12.40")
            verify(findChild(moment, "bpMomentResult").visible)
            verify(findChild(moment, "bpMomentPicture").visible)
            const entry = findChild(moment, "bpStack_2")
            verify(entry !== null)
            mouseClick(entry)
            compare(frames.count, 1)
            compare(frames.signalArguments[0][0], 2)
        }

        function test_aBlueprintFrameNamesItsBlockAndPlacesItInTheFile() {
            moment.stack = [{ title: "开火", place: "logic.gsbp#n2", current: true }]
            wait(0)
            const entry = findChild(moment, "bpStack_0")
            verify(entry !== null)
            compare(entry.detail, "logic.gsbp#n2")
            mouseClick(entry)
            compare(frames.count, 1)
            compare(frames.signalArguments[0][0], 0)
        }

        function test_aBlueprintStepShowsTheBlockTextItWasGiven() {
            timeline.lanes = [{ key: "code", title: "Steps" }]
            timeline.steps = [{ lane: "code", start: 1000, end: 1300, text: "按键 · F · 开火", tone: "action" }]
            wait(0)
            const shown = findChild(timeline, "bpStep")
            verify(shown !== null)
            compare(shown.Accessible.name, "按键 · F · 开火")
        }

        function test_theDebugListsShowBreakpointsAndWatches() {
            const point = findChild(lists, "bpBreakpointRow_0")
            verify(point !== null)
            waitForItemPolished(point.parent)
            mouseClick(point, point.width / 2, point.height / 2)
            compare(stopsAt.count, 1)
            compare(stopsAt.signalArguments[0][0], "n2")

            compare(findChild(lists, "bpWatchValue_0").text, "0.5 秒")
            const watch = findChild(lists, "bpWatchRow_0")
            verify(watch !== null)
            mouseClick(watch, watch.width / 3, watch.height / 2)
            compare(watched.count, 1)
            compare(watched.signalArguments[0][0], "n2")

            const drop = findChild(lists, "bpWatchRemove_0")
            verify(drop !== null)
            mouseMove(watch, watch.width / 3, watch.height / 2)
            tryVerify(() => drop.visible)
            waitForItemPolished(drop.parent)
            mouseClick(drop, drop.width / 2, drop.height / 2)
            compare(unwatched.count, 1)
            compare(unwatched.signalArguments[0][0], "n2")
            compare(unwatched.signalArguments[0][1], "duration")

            mouseClick(findChild(lists, "bpClearBreakpoints"))
            compare(clearedStops.count, 1)
        }

        function test_theDebugListsSayWhenTheyAreEmpty() {
            lists.breakpoints = []
            lists.watches = []
            wait(0)
            verify(findChild(lists, "bpNoBreakpoints").visible)
            verify(findChild(lists, "bpNoWatches").visible)
            verify(!findChild(lists, "bpClearBreakpoints").visible)
        }
    }
}
