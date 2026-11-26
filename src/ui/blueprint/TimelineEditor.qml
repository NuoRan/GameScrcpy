pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

FocusScope {
    id: editor

    property string nodeKey: ""
    property var model: null
    property var spec: ({})
    property string problem: ""
    property int trackIndex: -1
    property int selectedKey: -1
    property real playhead: 0
    property int renaming: -1

    readonly property var tracks: spec.tracks ?? []
    readonly property real length: Number(spec.length ?? 0) > 0 ? Number(spec.length) : 1
    readonly property var track: trackIndex >= 0 && trackIndex < tracks.length ? tracks[trackIndex] : null
    readonly property string kind: track !== null ? String(track.kind ?? "float") : ""
    readonly property var keys: track !== null ? (track.keys ?? []) : []
    readonly property int focusKey: selectedKey >= 0 && selectedKey < keys.length
                                    ? selectedKey
                                    : keys.findIndex(key => Math.abs(Number(key.t ?? 0) - playhead) < 0.0005)
    readonly property var key: focusKey >= 0 && focusKey < keys.length ? keys[focusKey] : null
    readonly property string title: String(spec.name ?? "")
    readonly property string summary: qsTr("Timeline · %1 s · %n track(s)", "", tracks.length).arg(number(length))
    readonly property real laneWidth: Math.max(1, frame.width - Theme.size.timelineHead - Theme.size.stroke)
    readonly property real edge: Theme.space.md
    readonly property real span: Math.max(1, laneWidth - 2 * edge)
    readonly property real step: {
        for (const candidate of [0.05, 0.1, 0.2, 0.25, 0.5, 1, 2, 5, 10, 30, 60]) {
            if (candidate / length * span >= Theme.size.timelineTick)
                return candidate
        }
        return length
    }
    readonly property var ticks: {
        const list = []
        for (let index = 0; index * step <= length + 0.000001; ++index)
            list.push(Math.round(index * step * 1000) / 1000)
        return list
    }
    readonly property var interpolations: [
        { value: "linear", text: qsTr("Linear") },
        { value: "constant", text: qsTr("Constant") },
        { value: "cubic", text: qsTr("Smooth") }
    ]

    objectName: "bpTimelineEditor"
    implicitWidth: Theme.size.timelineSheet - 2 * Theme.space.xxl
    implicitHeight: column.implicitHeight

    Component.onCompleted: reload()
    onModelChanged: reload()
    onNodeKeyChanged: {
        problem = ""
        trackIndex = -1
        selectedKey = -1
        playhead = 0
        renaming = -1
        reload()
    }

    Keys.onDeletePressed: {
        if (key !== null)
            removeKey(focusKey)
    }

    function number(value: real): string {
        return String(Math.round(value * 100) / 100)
    }

    function reload() {
        spec = model !== null && nodeKey !== "" ? model.timeline(nodeKey) : ({})
        if (trackIndex >= tracks.length || (trackIndex < 0 && tracks.length > 0))
            trackIndex = tracks.length > 0 ? 0 : -1
        if (selectedKey >= keys.length)
            selectedKey = -1
        playhead = Math.min(playhead, length)
    }

    function timeX(at: real): real {
        return edge + Math.max(0, Math.min(1, at / length)) * span
    }

    function xTime(x: real): real {
        return Math.round(Math.max(0, Math.min(length, (x - edge) / span * length)) * 100) / 100
    }

    function tone(kind: string): color {
        return BlueprintLook.pin(kind === "event" ? "exec" : kind === "point" ? "point" : "number")
    }

    function kindIcon(kind: string): string {
        return kind === "event" ? "zap" : kind === "point" ? "move" : "activity"
    }

    function valueOf(key: var, axis: string): real {
        if (axis === "")
            return Number(key.v ?? 0)
        return Number((key.v ?? ({}))[axis] ?? 0.5)
    }

    function sample(list: var, at: real, axis: string): real {
        if (list.length === 0)
            return axis === "" ? 0 : 0.5
        if (at <= Number(list[0].t ?? 0))
            return valueOf(list[0], axis)
        for (let index = 1; index < list.length; ++index) {
            const right = list[index]
            if (at > Number(right.t ?? 0))
                continue
            const left = list[index - 1]
            const from = Number(left.t ?? 0)
            const span = Number(right.t ?? 0) - from
            const interp = String(left.interp ?? "linear")
            let unit = span > 0 ? (at - from) / span : 1
            if (interp === "constant")
                unit = 0
            else if (interp === "cubic")
                unit = unit * unit * (3 - 2 * unit)
            return valueOf(left, axis) + (valueOf(right, axis) - valueOf(left, axis)) * unit
        }
        return valueOf(list[list.length - 1], axis)
    }

    function rangeOf(track: var): var {
        const values = String(track.kind ?? "float") === "float" ? (track.keys ?? []).map(key => Number(key.v ?? 0)) : []
        if (values.length === 0)
            return { low: 0, high: 1 }
        let low = Math.min(...values)
        let high = Math.max(...values)
        if (high - low < 0.000001) {
            low -= 0.5
            high += 0.5
        }
        return { low: low, high: high }
    }

    function copy(): var {
        return tracks.map(each => Object.assign({}, each, {
            keys: (each.keys ?? []).map(key => {
                const made = Object.assign({}, key)
                if (typeof key.v === "object" && key.v !== null)
                    made.v = Object.assign({}, key.v)
                return made
            })
        }))
    }

    function apply(list: var): bool {
        if (model === null)
            return false
        problem = model.editTimeline(nodeKey, "tracks", list)
        if (problem !== "")
            return false
        reload()
        return true
    }

    function pick(lane: int, keyIndex: int, at: real) {
        trackIndex = lane
        selectedKey = keyIndex
        playhead = at
        renaming = -1
        editor.forceActiveFocus()
    }

    function addTrack(kind: string) {
        const list = copy()
        const used = list.map(each => String(each.id ?? ""))
        let number = 1
        while (used.indexOf("k" + number) >= 0)
            ++number
        const base = kind === "event" ? qsTr("Event") : kind === "point" ? qsTr("Place") : qsTr("Value")
        const names = list.map(each => String(each.name ?? ""))
        let name = base
        for (let count = 2; names.indexOf(name) >= 0; ++count)
            name = base + " " + count
        const made = { id: "k" + number, name: name, kind: kind, keys: [] }
        if (kind === "float")
            made.keys = [{ t: 0, v: 0, interp: "linear" }, { t: length, v: 1, interp: "linear" }]
        else if (kind === "point")
            made.keys = [{ t: 0, v: { x: 0.5, y: 0.5 }, interp: "linear" },
                         { t: length, v: { x: 0.5, y: 0.5 }, interp: "linear" }]
        list.push(made)
        if (apply(list)) {
            trackIndex = list.length - 1
            selectedKey = -1
        }
    }

    function removeTrack(index: int) {
        const list = copy()
        list.splice(index, 1)
        if (apply(list)) {
            trackIndex = Math.min(index, tracks.length - 1)
            selectedKey = -1
        }
    }

    function renameTrack(index: int, name: string) {
        renaming = -1
        const list = copy()
        if (index < 0 || index >= list.length || name.trim() === "" || name === String(list[index].name ?? ""))
            return
        list[index].name = name.trim()
        apply(list)
    }

    function placeKey(list: var, lane: int, made: var) {
        const keysOf = list[lane].keys
        keysOf.push(made)
        keysOf.sort((left, right) => Number(left.t ?? 0) - Number(right.t ?? 0))
        if (apply(list)) {
            trackIndex = lane
            selectedKey = (tracks[lane].keys ?? []).findIndex(key => Math.abs(Number(key.t ?? 0) - made.t) < 0.0005)
            playhead = made.t
        }
    }

    function addKeyAt(lane: int, at: real) {
        const list = copy()
        if (lane < 0 || lane >= list.length)
            return
        const keysOf = list[lane].keys
        const taken = keysOf.findIndex(key => Math.abs(Number(key.t ?? 0) - at) < 0.0005)
        if (taken >= 0) {
            pick(lane, taken, at)
            return
        }
        const kindOf = String(list[lane].kind ?? "float")
        const made = { t: at }
        if (kindOf !== "event") {
            const before = keysOf.filter(key => Number(key.t ?? 0) <= at)
            made.interp = before.length > 0 ? String(before[before.length - 1].interp ?? "linear") : "linear"
            made.v = kindOf === "point"
                     ? { x: Math.round(sample(keysOf, at, "x") * 1000) / 1000,
                         y: Math.round(sample(keysOf, at, "y") * 1000) / 1000 }
                     : Math.round(sample(keysOf, at, "") * 1000) / 1000
        }
        placeKey(list, lane, made)
    }

    function removeKey(index: int) {
        const list = copy()
        if (trackIndex < 0 || index < 0 || index >= list[trackIndex].keys.length)
            return
        list[trackIndex].keys.splice(index, 1)
        if (apply(list))
            selectedKey = -1
    }

    function moveKey(lane: int, index: int, at: real, value: var) {
        const list = copy()
        const keysOf = list[lane].keys
        const moved = keysOf.splice(index, 1)[0]
        moved.t = Math.round(Math.max(0, Math.min(length, at)) * 100) / 100
        if (value !== undefined)
            moved.v = value
        placeKey(list, lane, moved)
    }

    function changeKey(changes: var) {
        if (key === null)
            return
        const list = copy()
        const keysOf = list[trackIndex].keys
        const changed = keysOf.splice(focusKey, 1)[0]
        Object.assign(changed, changes)
        placeKey(list, trackIndex, changed)
    }

    Column {
        id: column

        width: editor.width
        spacing: Theme.space.md

        Item {
            width: column.width
            height: Theme.size.buttonSmall

            Button {
                id: addTrackButton

                objectName: "bpTimelineAddTrack"
                anchors.verticalCenter: parent.verticalCenter
                small: true
                iconName: "plus"
                text: qsTr("Add track")
                onClicked: trackMenu.popup(addTrackButton, 0, addTrackButton.height)

                Menu {
                    id: trackMenu

                    objectName: "bpTimelineTrackMenu"

                    MenuItem {
                        objectName: "bpTimelineAddFloat"
                        iconName: "activity"
                        text: qsTr("Value track")
                        onTriggered: editor.addTrack("float")
                    }

                    MenuItem {
                        objectName: "bpTimelineAddPoint"
                        iconName: "move"
                        text: qsTr("Place track")
                        onTriggered: editor.addTrack("point")
                    }

                    MenuItem {
                        objectName: "bpTimelineAddEvent"
                        iconName: "zap"
                        text: qsTr("Event track")
                        onTriggered: editor.addTrack("event")
                    }
                }
            }

            Text {
                objectName: "bpTimelinePlayhead"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("%1 s").arg(editor.number(editor.playhead))
                color: Theme.colors.textSecondary
                font: Theme.type.cap.figures
            }
        }

        Rectangle {
            id: frame

            width: column.width
            height: Theme.size.timelineRuler + Theme.size.timelineLane * 5
            radius: Theme.radius.thumb
            color: Theme.glass.well
            border.width: Theme.size.stroke
            border.color: Theme.glass.wellStroke
            clip: true

            Item {
                id: ruler

                objectName: "bpTimelineRuler"
                x: Theme.size.timelineHead + Theme.size.stroke
                width: editor.laneWidth
                height: Theme.size.timelineRuler

                Repeater {
                    model: editor.ticks

                    delegate: Item {
                        id: tick

                        required property real modelData
                        required property int index

                        x: editor.timeX(modelData)
                        height: ruler.height

                        Text {
                            x: Theme.space.xs
                            y: Theme.space.xs
                            textFormat: Text.PlainText
                            text: qsTr("%1 s").arg(editor.number(tick.modelData))
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.figures
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.SizeHorCursor
                    onPressed: mouse => editor.pick(editor.trackIndex, -1, editor.xTime(mouse.x))
                    onPositionChanged: mouse => {
                        if (pressed)
                            editor.playhead = editor.xTime(mouse.x)
                    }
                }
            }

            Rectangle {
                y: Theme.size.timelineRuler
                width: frame.width
                height: Theme.size.stroke
                color: Theme.colors.strokeSubtle
            }

            Flickable {
                id: lanes

                y: Theme.size.timelineRuler + Theme.size.stroke
                width: frame.width
                height: frame.height - y
                contentHeight: laneColumn.height
                boundsBehavior: Flickable.StopAtBounds
                clip: true

                T.ScrollBar.vertical: ScrollBar {}

                Column {
                    id: laneColumn

                    width: lanes.width

                    Repeater {
                        model: editor.tracks.length

                        delegate: Item {
                            id: lane

                            required property int index
                            readonly property var modelData: editor.tracks[index] ?? ({})

                            readonly property string kind: String(modelData.kind ?? "float")
                            readonly property var list: modelData.keys ?? []
                            readonly property bool chosen: editor.trackIndex === index
                            readonly property var range: editor.rangeOf(modelData)
                            readonly property color tone: editor.tone(kind)
                            readonly property real inset: Theme.space.sm
                            readonly property string name: String(modelData.name ?? "") !== "" ? String(modelData.name)
                                                                                               : String(modelData.id ?? "")

                            function level(value: real): real {
                                return inset + (1 - (value - range.low) / (range.high - range.low)) * (height - 2 * inset)
                            }

                            function curve(axis: string): var {
                                const made = []
                                const steps = Math.max(2, Math.round(editor.span / Theme.space.xs))
                                for (let index = 0; index <= steps; ++index)
                                    made.push(Qt.point(editor.timeX(editor.length * index / steps),
                                                       lane.level(editor.sample(lane.list, editor.length * index / steps,
                                                                                axis))))
                                return made
                            }

                            objectName: "bpTimelineLane_" + index
                            width: laneColumn.width
                            height: Theme.size.timelineLane

                            Accessible.role: Accessible.ListItem
                            Accessible.name: qsTr("%1 · %n key(s)", "", list.length).arg(name)
                            Accessible.selected: chosen

                            Rectangle {
                                anchors.fill: parent
                                color: lane.chosen ? Theme.colors.stateSelected : "transparent"
                            }

                            Rectangle {
                                width: Theme.size.focusRing
                                height: parent.height
                                visible: lane.chosen
                                color: Theme.colors.accent
                            }

                            Item {
                                id: head

                                width: Theme.size.timelineHead
                                height: lane.height

                                MouseArea {
                                    anchors.fill: parent
                                    onPressed: editor.pick(lane.index, -1, editor.playhead)
                                }

                                Icon {
                                    id: kindMark

                                    x: Theme.space.md
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: editor.kindIcon(lane.kind)
                                    size: Theme.size.iconSmall
                                    color: lane.tone
                                }

                                Column {
                                    x: kindMark.x + kindMark.width + Theme.space.sm
                                    width: laneMore.x - x - Theme.space.xs
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Theme.space.xxs

                                    Text {
                                        width: parent.width
                                        visible: editor.renaming !== lane.index
                                        textFormat: Text.PlainText
                                        text: lane.name
                                        elide: Text.ElideRight
                                        color: Theme.colors.textPrimary
                                        font: Theme.type.label.font
                                    }

                                    TextField {
                                        id: renameField

                                        objectName: "bpTimelineTrackName_" + lane.index
                                        width: parent.width
                                        visible: editor.renaming === lane.index
                                        dense: true
                                        text: lane.name
                                        Accessible.name: qsTr("Track name")
                                        onVisibleChanged: {
                                            if (visible) {
                                                text = lane.name
                                                forceActiveFocus()
                                                selectAll()
                                            }
                                        }
                                        onAccepted: editor.renameTrack(lane.index, text)
                                        onActiveFocusChanged: {
                                            if (!activeFocus && visible)
                                                editor.renameTrack(lane.index, text)
                                        }
                                        Keys.onEscapePressed: editor.renaming = -1
                                    }

                                    Text {
                                        textFormat: Text.PlainText
                                        text: qsTr("%n key(s)", "", lane.list.length)
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.font
                                    }
                                }

                                Button {
                                    id: laneMore

                                    objectName: "bpTimelineTrackMore_" + lane.index
                                    anchors.right: parent.right
                                    anchors.rightMargin: Theme.space.sm
                                    anchors.verticalCenter: parent.verticalCenter
                                    tiny: true
                                    tone: "ghost"
                                    iconName: "dots"
                                    description: qsTr("More for “%1”").arg(lane.name)
                                    Accessible.name: description
                                    onClicked: laneMenu.popup(laneMore, 0, laneMore.height)

                                    Menu {
                                        id: laneMenu

                                        objectName: "bpTimelineTrackMenu_" + lane.index

                                        MenuItem {
                                            objectName: "bpTimelineRenameTrack"
                                            iconName: "pencil"
                                            text: qsTr("Rename")
                                            onTriggered: {
                                                editor.pick(lane.index, -1, editor.playhead)
                                                editor.renaming = lane.index
                                            }
                                        }

                                        MenuSeparator {}

                                        MenuItem {
                                            objectName: "bpTimelineRemoveTrack"
                                            iconName: "trash-2"
                                            text: qsTr("Delete track")
                                            danger: true
                                            onTriggered: editor.removeTrack(lane.index)
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                x: Theme.size.timelineHead
                                width: Theme.size.stroke
                                height: lane.height
                                color: Theme.colors.strokeSubtle
                            }

                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: lane.width
                                height: Theme.size.stroke
                                color: Theme.colors.strokeSubtle
                            }

                            Item {
                                id: body

                                objectName: "bpTimelineLaneBody_" + lane.index
                                x: Theme.size.timelineHead + Theme.size.stroke
                                width: editor.laneWidth
                                height: lane.height

                                Repeater {
                                    model: editor.ticks

                                    delegate: Rectangle {
                                        required property real modelData

                                        x: editor.timeX(modelData)
                                        width: Theme.size.stroke
                                        height: body.height
                                        color: Theme.colors.strokeSubtle
                                    }
                                }

                                Rectangle {
                                    y: body.height / 2
                                    width: body.width
                                    height: Theme.size.stroke
                                    visible: lane.kind === "event"
                                    color: Theme.colors.strokeDefault
                                }

                                Shape {
                                    anchors.fill: parent
                                    visible: lane.kind !== "event"
                                    preferredRendererType: Shape.CurveRenderer

                                    ShapePath {
                                        strokeColor: lane.tone
                                        strokeWidth: Theme.size.bpTransition
                                        fillColor: "transparent"
                                        joinStyle: ShapePath.RoundJoin
                                        capStyle: ShapePath.RoundCap

                                        PathPolyline {
                                            path: lane.kind === "event" ? [] : lane.curve(lane.kind === "point" ? "x" : "")
                                        }
                                    }

                                    ShapePath {
                                        strokeColor: Theme.colors.infoText
                                        strokeWidth: Theme.size.bpTransition
                                        fillColor: "transparent"
                                        joinStyle: ShapePath.RoundJoin
                                        capStyle: ShapePath.RoundCap

                                        PathPolyline {
                                            path: lane.kind === "point" ? lane.curve("y") : []
                                        }
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onPressed: mouse => editor.pick(lane.index, -1, editor.xTime(mouse.x))
                                    onPositionChanged: mouse => {
                                        if (pressed)
                                            editor.playhead = editor.xTime(mouse.x)
                                    }
                                    onDoubleClicked: mouse => editor.addKeyAt(lane.index, editor.xTime(mouse.x))
                                }

                                Repeater {
                                    model: lane.list.length

                                    delegate: Item {
                                        id: mark

                                        required property int index
                                        readonly property var modelData: lane.list[index] ?? ({})

                                        readonly property real at: Number(modelData.t ?? 0)
                                        readonly property bool chosen: lane.chosen && editor.focusKey === index
                                        readonly property real valueX: lane.kind === "point"
                                                                       ? editor.valueOf(modelData, "x")
                                                                       : editor.valueOf(modelData, "")
                                        property real dragAt: -1
                                        property real dragValue: NaN

                                        objectName: "bpTimelineKey_" + lane.index + "_" + index
                                        x: editor.timeX(dragAt >= 0 ? dragAt : at) - width / 2
                                        y: (lane.kind === "event" ? body.height / 2
                                            : lane.level(isNaN(dragValue) ? valueX : dragValue)) - height / 2
                                        width: Theme.size.timelineKey + Theme.space.sm
                                        height: width
                                        z: chosen ? 2 : 1

                                        Accessible.role: Accessible.Button
                                        Accessible.name: qsTr("Key at %1 s").arg(editor.number(at))

                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: Theme.size.timelineKey
                                            height: width
                                            rotation: 45
                                            antialiasing: true
                                            color: mark.chosen ? Theme.colors.accent : lane.tone
                                        }

                                        Rectangle {
                                            x: (parent.width - width) / 2
                                            y: lane.level(editor.valueOf(mark.modelData, "y")) - mark.y - height / 2
                                            width: Theme.size.bpMemberMark
                                            height: width
                                            radius: width / 2
                                            visible: lane.kind === "point"
                                            color: mark.chosen ? Theme.colors.accent : Theme.colors.infoText
                                        }

                                        MouseArea {
                                            property point origin
                                            property bool moved: false

                                            anchors.fill: parent
                                            cursorShape: lane.kind === "float" ? Qt.SizeAllCursor : Qt.SizeHorCursor
                                            onPressed: mouse => {
                                                origin = mapToItem(body, mouse.x, mouse.y)
                                                moved = false
                                                editor.pick(lane.index, mark.index, mark.at)
                                            }
                                            onPositionChanged: mouse => {
                                                const now = mapToItem(body, mouse.x, mouse.y)
                                                if (!moved && Math.abs(now.x - origin.x) < Theme.space.xs
                                                        && Math.abs(now.y - origin.y) < Theme.space.xs)
                                                    return
                                                moved = true
                                                mark.dragAt = editor.xTime(now.x)
                                                editor.playhead = mark.dragAt
                                                if (lane.kind === "float") {
                                                    const unit = 1 - (now.y - lane.inset) / (lane.height - 2 * lane.inset)
                                                    const value = lane.range.low + unit * (lane.range.high - lane.range.low)
                                                    mark.dragValue = Math.round(value * 100) / 100
                                                }
                                            }
                                            onReleased: {
                                                if (moved)
                                                    editor.moveKey(lane.index, mark.index, mark.dragAt,
                                                                   isNaN(mark.dragValue) ? undefined : mark.dragValue)
                                                mark.dragAt = -1
                                                mark.dragValue = NaN
                                            }
                                            onCanceled: {
                                                mark.dragAt = -1
                                                mark.dragValue = NaN
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                id: playheadLine

                x: Math.round(Theme.size.timelineHead + Theme.size.stroke + editor.timeX(editor.playhead))
                y: Theme.size.timelineRuler - Theme.size.bpArrow
                width: Theme.size.stroke
                height: frame.height - y
                visible: editor.tracks.length > 0
                color: Theme.colors.accent
            }

            Shape {
                x: playheadLine.x - Theme.size.bpArrow / 2
                y: Theme.size.timelineRuler - Theme.size.bpArrow
                width: Theme.size.bpArrow
                height: Theme.size.bpArrow
                visible: playheadLine.visible
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeWidth: -1
                    fillColor: Theme.colors.accent

                    startX: 0
                    startY: 0

                    PathLine { x: Theme.size.bpArrow; y: 0 }
                    PathLine { x: Theme.size.bpArrow / 2; y: Theme.size.bpArrow }
                    PathLine { x: 0; y: 0 }
                }
            }

            Column {
                objectName: "bpTimelineEmpty"
                anchors.centerIn: lanes
                visible: editor.tracks.length === 0
                spacing: Theme.space.md

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: qsTr("No tracks yet")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                Button {
                    id: firstTrack

                    anchors.horizontalCenter: parent.horizontalCenter
                    small: true
                    iconName: "plus"
                    text: qsTr("Add track")
                    onClicked: trackMenu.popup(firstTrack, 0, firstTrack.height)
                }
            }
        }

        Item {
            width: column.width
            height: Theme.size.settingCompact + Theme.space.sm

            Rectangle {
                width: parent.width
                height: Theme.size.stroke
                color: Theme.glass.divider
            }

            Row {
                id: inspector

                y: Theme.space.sm
                height: Theme.size.settingCompact
                spacing: Theme.space.md - Theme.space.xxs
                visible: editor.key !== null

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Time")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                NumberField {
                    objectName: "bpTimelineKeyTime"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.rangeNumber
                    dense: true
                    unit: qsTr("s")
                    showsMessage: false
                    value: editor.key !== null ? Number(editor.key.t ?? 0) : 0
                    numbers: NumberScale {
                        minimum: 0
                        maximum: editor.length
                        step: 0.05
                        decimals: 2
                        exact: true
                    }
                    Accessible.name: qsTr("Time")
                    onSubmitted: number => editor.changeKey({ t: number })
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: editor.kind === "float"
                    textFormat: Text.PlainText
                    text: qsTr("Value")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                NumberField {
                    objectName: "bpTimelineKeyValue"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.timelineValue
                    dense: true
                    visible: editor.kind === "float"
                    showsMessage: false
                    value: editor.key !== null && editor.kind === "float" ? Number(editor.key.v ?? 0) : 0
                    numbers: NumberScale {
                        minimum: -1000000
                        maximum: 1000000
                        step: 0.1
                        decimals: 2
                        exact: true
                    }
                    Accessible.name: qsTr("Value")
                    onSubmitted: number => editor.changeKey({ v: number })
                }

                NumberField {
                    objectName: "bpTimelineKeyX"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.timelineValue
                    dense: true
                    visible: editor.kind === "point"
                    prefix: qsTr("X")
                    showsMessage: false
                    value: editor.key !== null && editor.kind === "point" ? editor.valueOf(editor.key, "x") : 0
                    numbers: NumberScale {
                        minimum: 0
                        maximum: 1
                        step: 0.01
                        decimals: 3
                        exact: true
                    }
                    Accessible.name: qsTr("X")
                    onSubmitted: number => editor.changeKey({ v: { x: number, y: editor.valueOf(editor.key, "y") } })
                }

                NumberField {
                    objectName: "bpTimelineKeyY"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.timelineValue
                    dense: true
                    visible: editor.kind === "point"
                    prefix: qsTr("Y")
                    showsMessage: false
                    value: editor.key !== null && editor.kind === "point" ? editor.valueOf(editor.key, "y") : 0
                    numbers: NumberScale {
                        minimum: 0
                        maximum: 1
                        step: 0.01
                        decimals: 3
                        exact: true
                    }
                    Accessible.name: qsTr("Y")
                    onSubmitted: number => editor.changeKey({ v: { x: editor.valueOf(editor.key, "x"), y: number } })
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: editor.kind !== "event"
                    textFormat: Text.PlainText
                    text: qsTr("Between keys")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                SegmentedControl {
                    objectName: "bpTimelineKeyInterp"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: editor.kind !== "event"
                    small: true
                    model: editor.interpolations.map(choice => choice.text)
                    currentIndex: Math.max(0, editor.interpolations.findIndex(
                                               choice => choice.value === String(editor.key?.interp ?? "linear")))
                    Accessible.name: qsTr("Between keys")
                    onActivated: index => editor.changeKey({ interp: editor.interpolations[index].value })
                }
            }

            Button {
                objectName: "bpTimelineKeyDelete"
                anchors.right: parent.right
                y: Theme.space.sm + (Theme.size.settingCompact - height) / 2
                visible: editor.key !== null
                tiny: true
                tone: "ghost"
                iconName: "trash"
                description: qsTr("Delete this key")
                toolTip: description
                Accessible.name: description
                onClicked: editor.removeKey(editor.focusKey)
            }

            Button {
                objectName: "bpTimelineAddKey"
                y: Theme.space.sm + (Theme.size.settingCompact - height) / 2
                visible: editor.track !== null && editor.key === null
                small: true
                iconName: "plus"
                text: qsTr("Add a key at %1 s").arg(editor.number(editor.playhead))
                onClicked: editor.addKeyAt(editor.trackIndex, editor.playhead)
            }

            Text {
                objectName: "bpTimelineProblem"
                anchors.right: parent.right
                anchors.rightMargin: Theme.size.buttonTiny + Theme.space.sm
                y: Theme.space.sm + (Theme.size.settingCompact - height) / 2
                width: Math.min(implicitWidth, parent.width - inspector.width - Theme.space.lg)
                visible: editor.problem !== ""
                textFormat: Text.PlainText
                text: editor.problem
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignRight
                color: Theme.colors.dangerText
                font: Theme.type.cap.font
            }
        }
    }
}
