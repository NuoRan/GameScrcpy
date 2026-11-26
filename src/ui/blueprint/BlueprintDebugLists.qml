pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Item {
    id: lists

    property var breakpoints: []
    property var watches: []
    property var values: ({})
    property string current: ""

    signal breakpointChosen(string position)
    signal breakpointsCleared()
    signal watchChosen(string node)
    signal watchRemoved(string node, string pin)

    objectName: "bpDebugLists"
    implicitWidth: Theme.size.debugLists
    implicitHeight: column.implicitHeight + 2 * Theme.space.sm

    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Breakpoints and watched values")

    component Heading: Item {
        id: heading

        property string text
        property int count: 0

        width: parent ? parent.width : 0
        height: Theme.size.bpSection

        Row {
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: heading.text
                color: Theme.colors.textTertiary
                font: Theme.type.micro.font
            }

            Badge {
                anchors.verticalCenter: parent.verticalCenter
                visible: heading.count > 0
                neutral: true
                text: String(heading.count)
            }
        }
    }

    PopupSurface {
        anchors.fill: parent
    }

    Flickable {
        id: scroller

        x: Theme.space.md - Theme.space.xxs
        y: Theme.space.sm
        width: lists.width - 2 * x
        height: lists.height - 2 * Theme.space.sm
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: column

            width: scroller.width

            Heading {
                text: qsTr("Breakpoints")
                count: lists.breakpoints.length

                Text {
                    objectName: "bpClearBreakpoints"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: lists.breakpoints.length > 0
                    textFormat: Text.PlainText
                    text: qsTr("Remove all")
                    color: clearHover.hovered ? Theme.colors.textPrimary : Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    Accessible.role: Accessible.Button
                    Accessible.name: text
                    Accessible.onPressAction: lists.breakpointsCleared()

                    HoverHandler {
                        id: clearHover

                        cursorShape: Qt.PointingHandCursor
                    }

                    TapHandler {
                        onTapped: lists.breakpointsCleared()
                    }
                }
            }

            Repeater {
                model: lists.breakpoints.length

                delegate: ListRow {
                    id: point

                    required property int index
                    readonly property var entry: lists.breakpoints[index] ?? ({})
                    readonly property bool paused: lists.current !== "" && String(entry.position ?? "") === lists.current
                    readonly property bool active: entry.enabled !== false

                    objectName: "bpBreakpointRow_" + index
                    width: column.width
                    height: Theme.size.treeRow
                    current: point.paused
                    iconName: point.paused ? "pause" : ""
                    iconColor: Theme.colors.warningText
                    markerSlot: !point.paused
                    marker: point.active ? Theme.colors.danger : Theme.colors.textDisabled
                    text: String(point.entry.title ?? "")
                    detail: String(point.entry.pageTitle ?? "")
                    font: Theme.type.small.font
                    Accessible.name: String(entry.title ?? "") + " · " + String(entry.pageTitle ?? "")
                    onClicked: lists.breakpointChosen(String(point.entry.position ?? ""))
                }
            }

            Row {
                height: Theme.size.treeRow
                visible: lists.breakpoints.length === 0
                spacing: Theme.space.sm

                Text {
                    objectName: "bpNoBreakpoints"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("No breakpoints")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                Keycap {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "F9"
                }
            }

            Heading {
                text: qsTr("Watches")
                count: lists.watches.length
            }

            Repeater {
                model: lists.watches.length

                delegate: ListRow {
                    id: watch

                    required property int index
                    readonly property var entry: lists.watches[index] ?? ({})
                    readonly property string value: {
                        const key = String(entry.key ?? "")
                        const live = lists.values[key]
                        return live !== undefined && live !== null ? String(live) : String(entry.value ?? "")
                    }
                    readonly property bool known: entry.valid !== false && value !== ""

                    objectName: "bpWatchRow_" + index
                    width: column.width
                    height: Theme.size.treeRow
                    markerSlot: true
                    marker: BlueprintLook.pin(String(watch.entry.tone ?? "any"))
                    text: String(watch.entry.label ?? "")
                    note: String(watch.entry.title ?? "")
                    font: Theme.type.small.font
                    Accessible.name: String(entry.label ?? "") + " · " + String(entry.title ?? "") + " · "
                                     + (known ? value : qsTr("No value"))
                    onClicked: lists.watchChosen(String(watch.entry.node ?? ""))

                    Text {
                        objectName: "bpWatchValue_" + watch.index
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, watch.width / 2)
                        textFormat: Text.PlainText
                        text: watch.known ? watch.value : "—"
                        elide: Text.ElideLeft
                        horizontalAlignment: Text.AlignRight
                        color: watch.known ? Theme.colors.textPrimary : Theme.colors.textTertiary
                        font: Theme.type.mono.font
                    }

                    Button {
                        objectName: "bpWatchRemove_" + watch.index
                        anchors.verticalCenter: parent.verticalCenter
                        visible: watch.hovered || hovered || visualFocus
                        tiny: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Stop watching")
                        onClicked: lists.watchRemoved(String(watch.entry.node ?? ""), String(watch.entry.pin ?? ""))
                    }
                }
            }

            Text {
                objectName: "bpNoWatches"
                height: Theme.size.treeRow
                visible: lists.watches.length === 0
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                text: qsTr("No watched values")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }
        }
    }
}
