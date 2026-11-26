pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

import "Geometry.js" as Geometry

Item {
    id: timeline

    property var span: ({ start: 0, end: 0 })
    property real playhead: 0
    property bool live: true
    property var frames: []
    property var steps: []
    property var lanes: []
    property bool dragging: false
    property real dragAt: 0
    property real pendingSeek: -1
    readonly property real begin: span?.start ?? 0
    readonly property real length: Math.max(1, (span?.end ?? 0) - begin)
    readonly property real shown: dragging ? dragAt : Math.max(begin, Math.min(begin + length, playhead))
    readonly property var rows: (lanes ?? []).length > 1 ? lanes : [{ key: "", title: qsTr("Steps") }]
    readonly property real trackX: Theme.space.md + Theme.size.bpTrackLabel + Theme.space.sm
    readonly property real trackWidth: Math.max(1, width - trackX - Theme.space.md)

    signal seeked(real at)
    signal liveClicked()
    signal saveClicked()

    function xOf(at: real): real {
        return trackX + (at - begin) / length * trackWidth
    }

    function timeAt(x: real): real {
        return begin + Math.max(0, Math.min(1, (x - trackX) / trackWidth)) * length
    }

    function seekTo(x: real) {
        dragAt = timeAt(x)
        pendingSeek = dragAt
        Qt.callLater(timeline.flushSeek)
    }

    function flushSeek() {
        if (pendingSeek < 0)
            return
        const at = pendingSeek
        pendingSeek = -1
        seeked(at)
    }

    objectName: "bpTimeline"
    implicitWidth: Theme.size.workbenchCenter
    implicitHeight: footer.y + footer.height + Theme.space.xs

    Accessible.role: Accessible.Slider
    Accessible.name: qsTr("Timeline")
    Accessible.description: Geometry.preciseClock(shown - begin)

    Row {
        id: strip

        readonly property real cell: Theme.size.bpThumbWidth
        readonly property int slots: Math.max(1, Math.floor((timeline.trackWidth + spacing) / (cell + spacing)))
        readonly property var picks: {
            const list = timeline.frames ?? []
            const result = []
            if (list.length === 0)
                return result
            for (let slot = 0; slot < slots; ++slot) {
                const at = timeline.begin + (slot + 0.5) / slots * timeline.length
                let best = list[0]
                for (const frame of list) {
                    if (Math.abs(frame.at - at) < Math.abs(best.at - at))
                        best = frame
                }
                result.push({ at: best.at, source: best.source ?? "", from: timeline.begin + slot / slots
                              * timeline.length, to: timeline.begin + (slot + 1) / slots * timeline.length })
            }
            return result
        }

        objectName: "bpFrames"
        x: timeline.trackX
        y: Theme.space.xs
        width: timeline.trackWidth
        height: Theme.size.bpThumbHeight
        spacing: Theme.space.sm - Theme.space.xxs

        Repeater {
            model: strip.picks

            delegate: Rectangle {
                id: thumb

                required property var modelData
                readonly property bool current: timeline.shown >= modelData.from && timeline.shown < modelData.to
                                                || (timeline.shown >= timeline.begin + timeline.length
                                                    && modelData.to >= timeline.begin + timeline.length)

                width: strip.cell
                height: strip.height
                radius: Theme.radius.frame
                color: Theme.colors.videoBackdrop
                opacity: modelData.from > timeline.shown ? Theme.fadedOpacity : 1
                clip: true

                Image {
                    anchors.fill: parent
                    visible: thumb.modelData.source !== ""
                    source: thumb.modelData.source
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    retainWhileLoading: true
                    smooth: true
                }

                Rectangle {
                    anchors.fill: parent
                    radius: parent.radius
                    visible: thumb.current
                    color: "transparent"
                    border.width: Theme.size.focusRing
                    border.color: Theme.colors.accent
                }
            }
        }
    }

    Column {
        id: tracks

        y: strip.y + strip.height + Theme.space.xs
        width: parent.width

        Repeater {
            model: timeline.rows

            delegate: Item {
                id: lane

                required property var modelData
                required property int index
                readonly property string key: modelData.key ?? ""

                width: tracks.width
                height: Theme.size.timelineRow

                Text {
                    x: Theme.space.md
                    width: Theme.size.bpTrackLabel
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: lane.modelData.title ?? ""
                    elide: Text.ElideRight
                    color: Theme.colors.textSecondary
                    font: Theme.type.cap.font
                }

                Rectangle {
                    id: track

                    x: timeline.trackX
                    anchors.verticalCenter: parent.verticalCenter
                    width: timeline.trackWidth
                    height: Theme.size.timelineTrack
                    radius: Theme.radius.sm
                    color: Theme.glass.well

                    Repeater {
                        model: (timeline.steps ?? []).filter(step => timeline.rows.length <= 1 || (step.lane ?? "") === lane.key)

                        delegate: Rectangle {
                            id: stepItem

                            required property var modelData
                            readonly property bool current: timeline.shown >= modelData.start && timeline.shown <= modelData.end

                            objectName: "bpStep"
                            x: timeline.xOf(modelData.start) - timeline.trackX
                            y: (track.height - height) / 2
                            width: Math.max(Theme.size.stroke * 2, timeline.xOf(modelData.end) - timeline.trackX - x)
                            height: Theme.size.timelineStep
                            radius: Theme.radius.xs
                            color: lane.index === 0 ? Theme.glass.timelineStep : Theme.glass.timelineAction
                            border.width: current ? Theme.size.stroke : 0
                            border.color: Theme.colors.knob

                            Accessible.role: Accessible.StaticText
                            Accessible.name: modelData.text ?? ""

                            HoverHandler {
                                id: stepHover
                            }

                            Tooltip {
                                y: -height - Theme.space.xs
                                text: stepItem.modelData.text ?? ""
                                wanted: stepHover.hovered && text !== ""
                            }
                        }
                    }
                }
            }
        }
    }

    MouseArea {
        id: scrub

        x: timeline.trackX - Theme.size.bpPlayhead / 2
        y: strip.y
        width: timeline.trackWidth + Theme.size.bpPlayhead
        height: tracks.y + tracks.height - strip.y
        preventStealing: true
        cursorShape: Qt.SizeHorCursor
        onPressed: mouse => {
            timeline.dragging = true
            timeline.seekTo(scrub.mapToItem(timeline, mouse.x, mouse.y).x)
        }
        onPositionChanged: mouse => {
            if (scrub.pressed)
                timeline.seekTo(scrub.mapToItem(timeline, mouse.x, mouse.y).x)
        }
        onReleased: {
            timeline.flushSeek()
            timeline.dragging = false
        }
        onCanceled: timeline.dragging = false
    }

    Rectangle {
        objectName: "bpPlayhead"
        x: timeline.xOf(timeline.shown) - width / 2
        y: tracks.y + (Theme.size.timelineRow - Theme.size.timelineTrack) / 2 - Theme.space.xs
        width: Theme.size.focusRing
        height: tracks.height - (Theme.size.timelineRow - Theme.size.timelineTrack) + 2 * Theme.space.xs
        color: Theme.colors.accent
    }

    Item {
        id: footer

        y: tracks.y + tracks.height
        width: parent.width
        height: Theme.size.buttonTiny

        Text {
            objectName: "bpTimelineClock"
            x: Theme.space.md
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: qsTr("%1 / %2").arg(Geometry.preciseClock(timeline.shown - timeline.begin))
                                 .arg(Geometry.preciseClock(timeline.length))
            color: Theme.colors.textTertiary
            font: Theme.type.cap.figures
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: Theme.space.md
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Button {
                objectName: "bpLive"
                visible: !timeline.live
                tiny: true
                tone: "ghost"
                text: qsTr("Back to now")
                onClicked: timeline.liveClicked()
            }

            Button {
                objectName: "bpSaveSegment"
                tiny: true
                iconName: "save"
                text: qsTr("Keep this part")
                toolTip: qsTr("Save the last 5 minutes so they are not lost when debugging stops")
                onClicked: timeline.saveClicked()
            }
        }
    }
}
