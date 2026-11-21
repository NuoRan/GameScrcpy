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

        property string node: ""
        property var spec: ({})
        property string lastField: ""
        property var lastValue: null

        function timeline(key) {
            fake.node = key
            return fake.spec
        }

        function editTimeline(key, field, value) {
            fake.lastField = field
            fake.lastValue = value
            if (field === "tracks")
                fake.spec = Object.assign({}, fake.spec, { tracks: value })
            return ""
        }
    }

    TimelineEditor {
        id: editor

        width: Theme.size.guideWidth
        height: Theme.size.guideHeight
        model: fake
    }

    TestCase {
        name: "TimelineEditor"
        when: windowShown

        function resetTrack() {
            fake.lastField = ""
            fake.lastValue = null
            fake.spec = ({
                name: "Swipe",
                length: 2,
                loop: false,
                autoPlay: false,
                tracks: [
                    { id: "k1", name: "Place", kind: "point",
                      keys: [{ t: 0, v: { x: 0.33, y: 0.75 }, interp: "linear" },
                             { t: 1, v: { x: 0.5, y: 0.5 }, interp: "linear" }] }
                ]
            })
            editor.nodeKey = ""
            editor.nodeKey = "n2"
            editor.trackIndex = 0
        }

        function test_pointKeysShowTheirXAndY() {
            resetTrack()
            const x = findChild(editor, "bpTimelineKeyX")
            verify(x !== null)
            compare(x.text, "0.33")
            const y = findChild(editor, "bpTimelineKeyY")
            verify(y !== null)
            compare(y.text, "0.75")
            compare(findChild(editor, "bpTimelineKeyTime").text, "0")
        }

        function test_addKeyUsesTheChosenTime() {
            resetTrack()
            editor.playhead = 0.5
            editor.addKey()
            compare(fake.lastField, "tracks")
            const keys = fake.lastValue[0].keys
            compare(keys.length, 3)
            fuzzyCompare(keys[1].t, 0.5, 0.000001)
        }

        function test_addKeyWithoutAChosenTimeGoesAfterTheLastKey() {
            resetTrack()
            editor.playhead = -1
            editor.addKey()
            const keys = fake.lastValue[0].keys
            compare(keys.length, 3)
            fuzzyCompare(keys[2].t, 1.05, 0.000001)
        }

        function test_clickingTheCurveChoosesTheTime() {
            resetTrack()
            const area = findChild(editor, "bpTimelineCurveArea")
            verify(area !== null)
            compare(findChild(editor, "bpTimelinePlayhead").visible, false)
            mouseClick(area, area.width / 4, area.height / 2)
            fuzzyCompare(editor.playhead, 0.5, 0.02)
            const label = findChild(editor, "bpTimelinePlayhead")
            verify(label.visible)
            verify(label.text !== "")
        }
    }
}
