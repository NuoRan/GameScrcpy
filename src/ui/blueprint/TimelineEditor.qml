pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Item {
    id: editor

    property string nodeKey: ""
    property var model: null
    property string problem: ""
    property var spec: ({})
    property int trackIndex: -1
    property int selectedKey: -1
    property real playhead: -1

    readonly property var tracks: spec.tracks ?? []
    readonly property var current: trackIndex >= 0 && trackIndex < tracks.length ? tracks[trackIndex] : null
    readonly property bool hasTrack: current !== null
    readonly property bool valueTrack: hasTrack && ((current.kind ?? "float") === "float"
                                                    || (current.kind ?? "float") === "point")
    readonly property bool pointTrack: hasTrack && (current.kind ?? "float") === "point"
    readonly property real length: Number(spec.length ?? 1) > 0 ? Number(spec.length) : 1
    readonly property var currentKeys: hasTrack ? (current.keys ?? []) : []
    readonly property var interpChoices: [
        { value: "linear", text: qsTr("Linear") },
        { value: "constant", text: qsTr("Constant") },
        { value: "cubic", text: qsTr("Cubic") }
    ]

    signal closed()

    objectName: "bpTimelineEditor"
    implicitWidth: Theme.size.guideWidth
    implicitHeight: Theme.size.guideHeight

    function reload() {
        if (editor.nodeKey === "" || editor.model === null) {
            editor.spec = ({})
            editor.trackIndex = -1
            return
        }
        editor.spec = editor.model.timeline(editor.nodeKey)
        const count = editor.tracks.length
        if (count === 0)
            editor.trackIndex = -1
        else if (editor.trackIndex < 0 || editor.trackIndex >= count)
            editor.trackIndex = 0
        if (editor.selectedKey >= editor.currentKeys.length)
            editor.selectedKey = -1
        if (editor.playhead > editor.length)
            editor.playhead = editor.length
    }

    onNodeKeyChanged: {
        editor.problem = ""
        editor.trackIndex = 0
        editor.selectedKey = -1
        editor.playhead = -1
        editor.reload()
    }

    Component.onCompleted: editor.reload()

    onModelChanged: {
        editor.problem = ""
        editor.reload()
    }

    function trackCopy(): var {
        return editor.tracks.map(function (track) { return Object.assign({}, track) })
    }

    function keysOf(track: var): var {
        return (track.keys ?? []).map(function (key) { return Object.assign({}, key) })
    }

    function applyTracks(list: var): bool {
        if (editor.model === null)
            return false
        const said = editor.model.editTimeline(editor.nodeKey, "tracks", list)
        editor.problem = said
        if (said === "") {
            editor.reload()
            return true
        }
        return false
    }

    function nextTrackId(): string {
        let most = 0
        for (const track of editor.tracks) {
            const id = String(track.id ?? "")
            if (id.length > 1 && id[0] === "k") {
                const number = Number(id.substring(1))
                if (Number.isInteger(number) && number > most)
                    most = number
            }
        }
        return "k" + (most + 1)
    }

    function defaultKeys(kind: string): var {
        if (kind === "event")
            return [{ t: 0, interp: "linear" }]
        if (kind === "point")
            return [{ t: 0, v: { x: 0.5, y: 0.5 }, interp: "linear" },
                    { t: editor.length, v: { x: 0.5, y: 0.5 }, interp: "linear" }]
        return [{ t: 0, v: 0, interp: "linear" }, { t: editor.length, v: 1, interp: "linear" }]
    }

    function addTrack(kind: string) {
        const list = editor.trackCopy()
        list.push({ id: editor.nextTrackId(),
                    name: kind === "event" ? qsTr("Event") : kind === "point" ? qsTr("Place") : qsTr("Value"),
                    kind: kind, keys: editor.defaultKeys(kind) })
        if (editor.applyTracks(list)) {
            editor.trackIndex = list.length - 1
            editor.selectedKey = -1
        }
    }

    function removeTrack(index: int) {
        const list = editor.trackCopy()
        list.splice(index, 1)
        if (editor.applyTracks(list))
            editor.trackIndex = list.length === 0 ? -1 : Math.min(index, list.length - 1)
    }

    function renameTrack(text: string) {
        if (!editor.hasTrack)
            return
        const list = editor.trackCopy()
        list[editor.trackIndex].name = text
        editor.applyTracks(list)
    }

    function changeTrack(index: int) {
        editor.trackIndex = index
        editor.selectedKey = -1
    }

    function keyValue(key: var): real {
        const value = key.v ?? 0
        if (typeof value === "object")
            return Number(value.x ?? 0)
        return Number(value)
    }

    function keyPoint(key: var, axis: string): real {
        const point = key.v ?? ({})
        return Number(axis === "y" ? (point.y ?? 0) : (point.x ?? 0))
    }

    function newKeyTime(): real {
        const keys = editor.currentKeys
        let target = editor.playhead
        if (target >= 0) {
            const taken = keys.some(function (key) {
                return Math.abs(Number(key.t ?? 0) - target) < 0.000001
            })
            if (!taken)
                return target
        }
        let last = 0
        for (const key of keys)
            last = Math.max(last, Number(key.t ?? 0))
        let at = Math.min(editor.length, last + 0.05)
        while (at > 0 && keys.some(function (key) { return Math.abs(Number(key.t ?? 0) - at) < 0.000001 }))
            at = Math.max(0, at - 0.05)
        return at
    }

    function setPlayhead(at: real) {
        const keys = editor.currentKeys
        editor.playhead = Math.min(editor.length, Math.max(0, at))
        editor.selectedKey = -1
        const near = keys.findIndex(function (key) {
            return Math.abs(Number(key.t ?? 0) - editor.playhead) < 0.000001
        })
        if (near >= 0)
            editor.selectedKey = near
    }

    function addKey() {
        if (!editor.hasTrack)
            return
        const list = editor.trackCopy()
        const keys = editor.keysOf(list[editor.trackIndex])
        const at = Math.min(editor.length, Math.max(0, editor.newKeyTime()))
        let entry = { t: at, interp: "linear" }
        if (editor.valueTrack) {
            const kind = list[editor.trackIndex].kind
            let previous = null
            for (const key of keys) {
                if (Number(key.t ?? 0) <= at)
                    previous = key
            }
            if (kind === "point") {
                const point = previous !== null ? (previous.v ?? ({ x: 0.5, y: 0.5 })) : { x: 0.5, y: 0.5 }
                entry.v = { x: Number(point.x ?? 0.5), y: Number(point.y ?? 0.5) }
            } else {
                entry.v = previous !== null ? editor.keyValue(previous) : 0
            }
            entry.interp = previous !== null ? (previous.interp ?? "linear") : "linear"
        }
        keys.push(entry)
        keys.sort(function (left, right) { return Number(left.t ?? 0) - Number(right.t ?? 0) })
        list[editor.trackIndex].keys = keys
        if (editor.applyTracks(list))
            editor.selectedKey = -1
    }

    function removeKey(index: int) {
        if (!editor.hasTrack)
            return
        const list = editor.trackCopy()
        const keys = editor.keysOf(list[editor.trackIndex])
        keys.splice(index, 1)
        list[editor.trackIndex].keys = keys
        if (editor.applyTracks(list))
            editor.selectedKey = -1
    }

    function setKeyTime(index: int, at: real) {
        if (!editor.hasTrack)
            return
        const list = editor.trackCopy()
        const keys = editor.keysOf(list[editor.trackIndex])
        if (index < 0 || index >= keys.length)
            return
        keys[index].t = Math.min(editor.length, Math.max(0, at))
        keys.sort(function (left, right) { return Number(left.t ?? 0) - Number(right.t ?? 0) })
        list[editor.trackIndex].keys = keys
        editor.applyTracks(list)
    }

    function setKeyValue(index: int, value: real) {
        if (!editor.hasTrack)
            return
        const list = editor.trackCopy()
        const keys = editor.keysOf(list[editor.trackIndex])
        if (index < 0 || index >= keys.length)
            return
        if (list[editor.trackIndex].kind === "point") {
            const point = Object.assign({ x: 0.5, y: 0.5 }, keys[index].v ?? ({}))
            point.x = value
            keys[index].v = point
        } else {
            keys[index].v = value
        }
        list[editor.trackIndex].keys = keys
        editor.applyTracks(list)
    }

    function setKeyPoint(index: int, axis: string, value: real) {
        if (!editor.hasTrack)
            return
        const list = editor.trackCopy()
        const keys = editor.keysOf(list[editor.trackIndex])
        if (index < 0 || index >= keys.length)
            return
        const point = Object.assign({ x: 0.5, y: 0.5 }, keys[index].v ?? ({}))
        if (axis === "y")
            point.y = value
        else
            point.x = value
        keys[index].v = point
        list[editor.trackIndex].keys = keys
        editor.applyTracks(list)
    }

    function setKeyInterp(index: int, interp: string) {
        if (!editor.hasTrack)
            return
        const list = editor.trackCopy()
        const keys = editor.keysOf(list[editor.trackIndex])
        if (index < 0 || index >= keys.length)
            return
        keys[index].interp = interp
        list[editor.trackIndex].keys = keys
        editor.applyTracks(list)
    }

    function interpIndex(key: var): int {
        const interp = key !== null && key !== undefined ? (key.interp ?? "linear") : "linear"
        for (let index = 0; index < editor.interpChoices.length; ++index) {
            if (editor.interpChoices[index].value === interp)
                return index
        }
        return 0
    }

    function sampleFloat(track: var, at: real): real {
        return editor.sampleAt(track, at, "")
    }

    function pointAt(track: var, at: real): var {
        return { x: editor.sampleAt(track, at, "x"), y: editor.sampleAt(track, at, "y") }
    }

    function sampleAt(track: var, at: real, axis: string): real {
        const keys = (track.keys ?? []).slice()
        keys.sort(function (left, right) { return Number(left.t ?? 0) - Number(right.t ?? 0) })
        if (keys.length === 0)
            return axis === "" ? 0 : 0.5
        const valueOf = function (key) {
            if (axis === "")
                return Number(key.v ?? 0)
            const point = key.v ?? ({})
            return Number(axis === "y" ? (point.y ?? 0.5) : (point.x ?? 0.5))
        }
        if (at <= Number(keys[0].t ?? 0))
            return valueOf(keys[0])
        const last = keys[keys.length - 1]
        if (at >= Number(last.t ?? 0))
            return valueOf(last)
        let index = 1
        while (index < keys.length && Number(keys[index].t ?? 0) <= at) {
            index += 1
        }
        const right = keys[index]
        const left = keys[index - 1]
        const span = Number(right.t ?? 0) - Number(left.t ?? 0)
        let unit = span > 0 ? (at - Number(left.t ?? 0)) / span : 1
        if ((left.interp ?? "linear") === "constant")
            unit = 0
        else if ((left.interp ?? "linear") === "cubic")
            unit = unit * unit * (3 - 2 * unit)
        return valueOf(left) + (valueOf(right) - valueOf(left)) * unit
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius.lg
        color: Theme.colors.bgElevated
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeDefault
    }

    Column {
        id: page

        x: Theme.space.lg
        y: Theme.space.lg
        width: parent.width - 2 * Theme.space.lg
        height: parent.height - 2 * Theme.space.lg
        spacing: Theme.space.md

        Row {
            id: head

            width: page.width
            spacing: Theme.space.md

            Column {
                width: parent.width - closeButton.width - parent.spacing
                spacing: Theme.space.xxs

                Text {
                    objectName: "bpTimelineTitle"
                    width: parent.width
                    textFormat: Text.PlainText
                    text: qsTr("Timeline · %1").arg(editor.spec.name ?? "")
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.heading.size
                    font.weight: Theme.type.heading.weight
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: qsTr("%1 s · %2 track(s) · Events fire on their keys, values follow the curve")
                              .arg(editor.length).arg(editor.tracks.length)
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }
            }

            Button {
                id: closeButton

                objectName: "bpTimelineClose"
                anchors.verticalCenter: parent.verticalCenter
                tone: "ghost"
                text: qsTr("Close")
                onClicked: editor.closed()
            }
        }

        Row {
            id: addRow

            width: page.width
            spacing: Theme.space.sm

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("Add a track")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }

            Button {
                objectName: "bpTimelineAddFloat"
                small: true
                text: qsTr("Float")
                onClicked: editor.addTrack("float")
            }

            Button {
                objectName: "bpTimelineAddPoint"
                small: true
                text: qsTr("Point")
                onClicked: editor.addTrack("point")
            }

            Button {
                objectName: "bpTimelineAddEvent"
                small: true
                text: qsTr("Event")
                onClicked: editor.addTrack("event")
            }
        }

        Row {
            id: body

            width: page.width
            height: page.height - head.height - addRow.height - problemText.height - 3 * page.spacing
            spacing: Theme.space.lg

            Rectangle {
                id: trackBox

                width: Theme.size.bpNodeWidth
                height: body.height
                radius: Theme.radius.md
                color: Theme.colors.bgSunken
                border.width: Theme.size.stroke
                border.color: Theme.colors.strokeSubtle
                clip: true

                Flickable {
                    anchors.fill: parent
                    anchors.margins: Theme.space.xs
                    contentHeight: trackColumn.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true

                    Column {
                        id: trackColumn

                        width: parent.width

                        Repeater {
                            model: editor.tracks

                            delegate: Rectangle {
                                id: trackRow

                                required property var modelData
                                required property int index

                                width: trackColumn.width
                                height: Theme.size.bpItem
                                radius: Theme.radius.xs
                                color: editor.trackIndex === trackRow.index ? Theme.colors.accentSubtle
                                                                            : "transparent"

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: editor.changeTrack(trackRow.index)
                                }

                                Row {
                                    anchors.fill: parent
                                    anchors.leftMargin: Theme.space.xs
                                    anchors.rightMargin: Theme.space.xs
                                    spacing: Theme.space.xs

                                    Icon {
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: (trackRow.modelData.kind ?? "float") === "event" ? "zap"
                                              : (trackRow.modelData.kind ?? "float") === "point" ? "move" : "activity"
                                        size: Theme.size.iconSmall
                                        color: Theme.colors.textTertiary
                                    }

                                    Text {
                                        width: parent.width - Theme.size.iconSmall - deleteTrack.width - 2 * parent.spacing
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: (trackRow.modelData.name ?? "") !== "" ? trackRow.modelData.name
                                                                                     : (trackRow.modelData.id ?? "")
                                        elide: Text.ElideRight
                                        color: Theme.colors.textPrimary
                                        font.pixelSize: Theme.type.label.size
                                    }

                                    Button {
                                        id: deleteTrack

                                        anchors.verticalCenter: parent.verticalCenter
                                        iconName: "trash-2"
                                        tone: "ghost"
                                        small: true
                                        toolTip: qsTr("Delete this track and its wires")
                                        onClicked: editor.removeTrack(trackRow.index)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Column {
                id: keys

                width: body.width - trackBox.width - body.spacing
                height: body.height
                spacing: Theme.space.sm

                Column {
                    id: nameBox

                    width: parent.width
                    spacing: Theme.space.xxs

                    Text {
                        textFormat: Text.PlainText
                        text: qsTr("Name of the track")
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                    }

                    TextField {
                        id: trackName

                        objectName: "bpTimelineTrackName"
                        width: parent.width
                        enabled: editor.hasTrack
                        text: editor.current !== null ? (editor.current.name ?? "") : ""
                        placeholderText: editor.current !== null ? String(editor.current.id ?? "") : ""
                        onEditingFinished: editor.renameTrack(trackName.text)
                    }
                }

                Row {
                    id: columnNames

                    width: parent.width
                    spacing: Theme.space.xs

                    Text {
                        width: Theme.size.numberField
                        textFormat: Text.PlainText
                        text: qsTr("Time (s)")
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }

                    Text {
                        width: editor.pointTrack ? Theme.size.numberField : Theme.size.numberField * 2
                        visible: editor.valueTrack
                        textFormat: Text.PlainText
                        text: editor.pointTrack ? qsTr("X") : qsTr("Value")
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }

                    Text {
                        width: Theme.size.numberField
                        visible: editor.pointTrack
                        textFormat: Text.PlainText
                        text: qsTr("Y")
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }

                    Text {
                        width: Theme.size.numberField * 2
                        visible: editor.valueTrack
                        textFormat: Text.PlainText
                        text: qsTr("Between keys")
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }
                }

                Item {
                    width: parent.width
                    height: keys.height - nameBox.height - columnNames.height - addKey.height - curveBox.height
                            - footerRow.height - 5 * keys.spacing

                    Flickable {
                        anchors.fill: parent
                        contentHeight: keyColumn.implicitHeight
                        boundsBehavior: Flickable.StopAtBounds
                        clip: true

                        Column {
                            id: keyColumn

                            width: parent.width

                            Repeater {
                                model: editor.currentKeys

                                delegate: Rectangle {
                                    id: keyRow

                                    required property var modelData
                                    required property int index

                                    width: keyColumn.width
                                    height: Theme.size.bpKvRow
                                    radius: Theme.radius.xs
                                    color: editor.selectedKey === keyRow.index ? Theme.colors.accentSubtle
                                                                               : "transparent"

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: editor.selectedKey = keyRow.index
                                    }

                                    Row {
                                        anchors.fill: parent
                                        spacing: Theme.space.xs

                                        NumberField {
                                            objectName: "bpTimelineKeyTime"
                                            width: Theme.size.numberField
                                            value: Number(keyRow.modelData.t ?? 0)
                                            numbers: NumberScale {
                                                minimum: 0
                                                maximum: editor.length
                                                step: 0.05
                                                decimals: 2
                                                exact: true
                                            }
                                            onSubmitted: number => editor.setKeyTime(keyRow.index, number)
                                        }

                                        NumberField {
                                            objectName: editor.pointTrack ? "bpTimelineKeyX" : "bpTimelineKeyValue"
                                            width: editor.pointTrack ? Theme.size.numberField
                                                                     : Theme.size.numberField * 2
                                            visible: editor.valueTrack
                                            value: editor.keyValue(keyRow.modelData)
                                            numbers: NumberScale {
                                                minimum: editor.pointTrack ? 0 : -100000
                                                maximum: editor.pointTrack ? 1 : 100000
                                                step: editor.pointTrack ? 0.01 : 0.1
                                                decimals: 2
                                                exact: true
                                            }
                                            onSubmitted: number => editor.setKeyValue(keyRow.index, number)
                                        }

                                        NumberField {
                                            objectName: "bpTimelineKeyY"
                                            width: Theme.size.numberField
                                            visible: editor.pointTrack
                                            value: editor.keyPoint(keyRow.modelData, "y")
                                            numbers: NumberScale {
                                                minimum: 0
                                                maximum: 1
                                                step: 0.01
                                                decimals: 2
                                                exact: true
                                            }
                                            onSubmitted: number => editor.setKeyPoint(keyRow.index, "y", number)
                                        }

                                        Select {
                                            width: Theme.size.numberField * 2
                                            visible: editor.valueTrack
                                            model: editor.interpChoices
                                            textRole: "text"
                                            currentIndex: editor.interpIndex(keyRow.modelData)
                                            onActivated: index => editor.setKeyInterp(keyRow.index,
                                                                                      editor.interpChoices[index].value)
                                        }

                                        Button {
                                            iconName: "trash-2"
                                            tone: "ghost"
                                            small: true
                                            toolTip: qsTr("Delete this key")
                                            onClicked: editor.removeKey(keyRow.index)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Button {
                    id: addKey

                    objectName: "bpTimelineAddKey"
                    enabled: editor.hasTrack
                    small: true
                    text: qsTr("Add key")
                    onClicked: editor.addKey()
                }

                Rectangle {
                    id: curveBox

                    width: parent.width
                    height: Theme.size.extensionChart
                    radius: Theme.radius.md
                    color: Theme.colors.bgSunken
                    border.width: Theme.size.stroke
                    border.color: Theme.colors.strokeSubtle
                    clip: true

                    Canvas {
                        id: curve

                        anchors.fill: parent
                        anchors.margins: Theme.space.sm

                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.clearRect(0, 0, width, height)
                            ctx.strokeStyle = Theme.colors.strokeSubtle
                            ctx.lineWidth = Theme.size.stroke
                            for (let line = 0; line <= 4; ++line) {
                                const y = height * line / 4
                                ctx.beginPath()
                                ctx.moveTo(0, y)
                                ctx.lineTo(width, y)
                                ctx.stroke()
                            }
                            const track = editor.current
                            if (track === null)
                                return
                            const points = (track.kind ?? "float") === "point"
                            const draw = (axis, color) => {
                                ctx.beginPath()
                                for (let step = 0; step <= 48; ++step) {
                                    const at = editor.length * step / 48
                                    const value = points ? editor.pointAt(track, at)[axis]
                                                         : editor.sampleFloat(track, at)
                                    const x = width * step / 48
                                    const y = height - height * Math.min(1, Math.max(0, value))
                                    if (step === 0)
                                        ctx.moveTo(x, y)
                                    else
                                        ctx.lineTo(x, y)
                                }
                                ctx.strokeStyle = color
                                ctx.lineWidth = Theme.size.bpTransition
                                ctx.stroke()
                            }
                            if (points) {
                                draw("x", Theme.colors.accent)
                                draw("y", Theme.colors.infoText)
                            } else {
                                draw("", Theme.colors.accent)
                            }
                            ctx.fillStyle = Theme.colors.accent
                            for (const key of (track.keys ?? [])) {
                                const at = Number(key.t ?? 0)
                                const value = points ? editor.pointAt(track, at).x : editor.sampleFloat(track, at)
                                const x = width * Math.min(1, Math.max(0, at / editor.length))
                                const y = height - height * Math.min(1, Math.max(0, value))
                                ctx.beginPath()
                                ctx.arc(x, y, Theme.size.bpFlowDot / 2, 0, Math.PI * 2)
                                ctx.fill()
                            }
                            if (editor.playhead >= 0) {
                                const x = width * Math.min(1, Math.max(0, editor.playhead / editor.length))
                                ctx.strokeStyle = Theme.colors.accentEdge
                                ctx.lineWidth = Theme.size.stroke
                                ctx.beginPath()
                                ctx.moveTo(x, 0)
                                ctx.lineTo(x, height)
                                ctx.stroke()
                            }
                        }

                        Connections {
                            target: editor

                            function onSpecChanged() { curve.requestPaint() }
                            function onTrackIndexChanged() { curve.requestPaint() }
                            function onPlayheadChanged() { curve.requestPaint() }
                        }
                    }

                    MouseArea {
                        objectName: "bpTimelineCurveArea"
                        x: curve.x
                        y: curve.y
                        width: curve.width
                        height: curve.height
                        enabled: editor.hasTrack
                        cursorShape: Qt.CrossCursor
                        onClicked: mouse => editor.setPlayhead(mouse.x / curve.width * editor.length)
                    }

                    Text {
                        objectName: "bpTimelinePlayhead"

                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space.sm
                        anchors.top: parent.top
                        anchors.topMargin: Theme.space.xxs
                        visible: editor.playhead >= 0
                        textFormat: Text.PlainText
                        text: qsTr("New keys at %1 s").arg(Number(editor.playhead.toFixed(2)))
                        color: Theme.colors.accentText
                        font.pixelSize: Theme.type.micro.size
                    }

                    Text {
                        x: Theme.space.sm
                        y: parent.height - height - Theme.space.xxs
                        visible: editor.pointTrack
                        textFormat: Text.PlainText
                        text: qsTr("X")
                        color: Theme.colors.accent
                        font.pixelSize: Theme.type.micro.size
                    }

                    Text {
                        x: Theme.space.sm + Theme.size.bpFlowDot * 2
                        y: parent.height - height - Theme.space.xxs
                        visible: editor.pointTrack
                        textFormat: Text.PlainText
                        text: qsTr("Y")
                        color: Theme.colors.infoText
                        font.pixelSize: Theme.type.micro.size
                    }
                }

                Row {
                    id: footerRow

                    width: parent.width
                    spacing: Theme.space.md

                    Text {
                        width: parent.width - Theme.size.numberField
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("0 s")
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }

                    Text {
                        width: Theme.size.numberField
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignRight
                        textFormat: Text.PlainText
                        text: qsTr("%1 s").arg(editor.length)
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }
                }
            }
        }

        Text {
            id: problemText

            width: page.width
            visible: editor.problem !== ""
            textFormat: Text.PlainText
            text: editor.problem
            wrapMode: Text.Wrap
            color: Theme.colors.dangerText
            font.pixelSize: Theme.type.caption.size
        }
    }
}
