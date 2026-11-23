import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Blueprint

Item {
    id: root

    width: 1400
    height: 1000

    QtObject {
        id: fake

        property var spec: ({})
        property string lastField: ""
        property var lastValue: null
        property int edits: 0

        function timeline(key) {
            return fake.spec
        }

        function editTimeline(key, field, value) {
            fake.lastField = field
            fake.lastValue = value
            fake.edits += 1
            if (field === "tracks")
                fake.spec = Object.assign({}, fake.spec, { tracks: value })
            return ""
        }
    }

    TimelineEditor {
        id: editor

        width: Theme.size.timelineSheet - 2 * Theme.space.xxl
        model: fake
    }

    TestCase {
        name: "TimelineEditor"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function load() {
            fake.lastField = ""
            fake.lastValue = null
            fake.edits = 0
            fake.spec = ({
                name: "Swipe",
                length: 2,
                tracks: [
                    { id: "k1", name: "Place", kind: "point",
                      keys: [{ t: 0, v: { x: 0.33, y: 0.75 }, interp: "linear" },
                             { t: 1, v: { x: 0.5, y: 0.5 }, interp: "linear" }] },
                    { id: "k2", name: "Fire", kind: "event", keys: [{ t: 0.5 }] }
                ]
            })
            editor.nodeKey = ""
            editor.nodeKey = "n2"
            wait(0)
        }

        function laneBody(index) {
            const body = findChild(editor, "bpTimelineLaneBody_" + index)
            verify(body !== null)
            return body
        }

        function test_theSummaryNamesTheLengthAndTheTracks() {
            load()
            compare(editor.title, "Swipe")
            compare(editor.summary, "Timeline · 2 s · 2 track(s)")
        }

        function test_aPointKeyUnderThePlayheadShowsItsTimeXAndY() {
            load()
            compare(editor.trackIndex, 0)
            compare(editor.playhead, 0)
            tryVerify(() => findChild(editor, "bpTimelineKeyX").visible)
            compare(findChild(editor, "bpTimelineKeyX").text, "0.33")
            compare(findChild(editor, "bpTimelineKeyY").text, "0.75")
            compare(findChild(editor, "bpTimelineKeyTime").text, "0")
            verify(!findChild(editor, "bpTimelineKeyValue").visible)
            verify(!findChild(editor, "bpTimelineAddKey").visible)
        }

        function test_clickingTheRulerMovesThePlayheadAndOffersANewKey() {
            load()
            const ruler = findChild(editor, "bpTimelineRuler")
            mouseClick(ruler, editor.timeX(0.5), ruler.height / 2)
            fuzzyCompare(editor.playhead, 0.5, 0.02)
            const add = findChild(editor, "bpTimelineAddKey")
            tryVerify(() => add.visible)
            verify(add.text.indexOf("0.5") >= 0)
            compare(findChild(editor, "bpTimelinePlayhead").text, "0.5 s")
        }

        function test_aNewKeyGoesWhereThePlayheadIsAndKeepsTheCurve() {
            load()
            editor.playhead = 0.5
            wait(0)
            const add = findChild(editor, "bpTimelineAddKey")
            mouseClick(add, add.width / 2, add.height / 2)
            compare(fake.lastField, "tracks")
            const keys = fake.lastValue[0].keys
            compare(keys.length, 3)
            fuzzyCompare(keys[1].t, 0.5, 0.000001)
            fuzzyCompare(keys[1].v.x, 0.415, 0.001)
            fuzzyCompare(keys[1].v.y, 0.625, 0.001)
            compare(editor.focusKey, 1)
        }

        function test_anEventKeyHasNoValue() {
            load()
            const body = laneBody(1)
            mouseDoubleClickSequence(body, editor.timeX(1.5), body.height / 2)
            const keys = fake.lastValue[1].keys
            compare(keys.length, 2)
            fuzzyCompare(keys[1].t, 1.5, 0.02)
            verify(keys[1].v === undefined)
            verify(!findChild(editor, "bpTimelineKeyInterp").visible)
        }

        function test_draggingAKeyMovesItInTime() {
            load()
            const body = laneBody(0)
            const key = findChild(editor, "bpTimelineKey_0_1")
            verify(key !== null)
            const from = key.mapToItem(body, key.width / 2, key.height / 2)
            const to = editor.timeX(1.5)
            mousePress(body, from.x, from.y)
            mouseMove(body, (from.x + to) / 2, from.y)
            mouseMove(body, to, from.y)
            mouseRelease(body, to, from.y)
            const keys = fake.lastValue[0].keys
            fuzzyCompare(keys[1].t, 1.5, 0.02)
            fuzzyCompare(keys[1].v.x, 0.5, 0.000001)
        }

        function test_deleteRemovesTheChosenKey() {
            load()
            const key = findChild(editor, "bpTimelineKey_0_1")
            mouseClick(key, key.width / 2, key.height / 2)
            compare(editor.focusKey, 1)
            keyClick(Qt.Key_Delete)
            compare(fake.lastValue[0].keys.length, 1)
        }

        function test_theTrackMenuAddsATrackOfTheChosenKind() {
            load()
            const add = findChild(editor, "bpTimelineAddTrack")
            mouseClick(add, add.width / 2, add.height / 2)
            const menu = findChild(editor, "bpTimelineTrackMenu")
            tryVerify(() => menu.opened)
            waitForPolish(menu.contentItem)
            mouseClick(findChild(menu.contentItem, "bpTimelineAddFloat"))
            const tracks = fake.lastValue
            compare(tracks.length, 3)
            compare(tracks[2].kind, "float")
            compare(tracks[2].id, "k3")
            compare(tracks[2].keys.length, 2)
            compare(editor.trackIndex, 2)
        }

        function test_aTrackIsRenamedFromItsMenu() {
            load()
            const more = findChild(editor, "bpTimelineTrackMore_1")
            mouseClick(more, more.width / 2, more.height / 2)
            const menu = findChild(findChild(editor, "bpTimelineLane_1"), "bpTimelineTrackMenu_1")
            tryVerify(() => menu.opened)
            waitForPolish(menu.contentItem)
            mouseClick(findChild(menu.contentItem, "bpTimelineRenameTrack"))
            const field = findChild(editor, "bpTimelineTrackName_1")
            tryVerify(() => field.visible && field.activeFocus)
            field.text = "Shoot"
            keyClick(Qt.Key_Return)
            compare(fake.lastValue[1].name, "Shoot")
            compare(editor.renaming, -1)
        }

        function test_withoutTracksTheEditorOffersOne() {
            fake.spec = ({ name: "Empty", length: 1, tracks: [] })
            editor.nodeKey = ""
            editor.nodeKey = "n3"
            wait(0)
            verify(findChild(editor, "bpTimelineEmpty").visible)
            verify(!findChild(editor, "bpTimelineAddKey").visible)
        }
    }
}
