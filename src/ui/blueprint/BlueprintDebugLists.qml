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
    implicitWidth: Theme.size.workbenchSidebar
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
            x: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: heading.text
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.micro.size
                font.weight: Theme.type.micro.weight
                font.letterSpacing: Theme.type.micro.letterSpacing
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(height, number.implicitWidth + 2 * Theme.space.xs)
                height: Theme.size.badge
                radius: height / 2
                visible: heading.count > 0
                color: Theme.colors.statePress

                Text {
                    id: number

                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: heading.count
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
                }
            }
        }
    }

    PopupSurface {
        anchors.fill: parent
    }

    Flickable {
        id: scroller

        x: Theme.space.sm
        y: Theme.space.sm
        width: lists.width - 2 * Theme.space.sm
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

                Button {
                    objectName: "bpClearBreakpoints"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "ghost"
                    text: qsTr("Remove all")
                    enabled: lists.breakpoints.length > 0
                    onClicked: lists.breakpointsCleared()
                }
            }

            Repeater {
                model: lists.breakpoints.length

                delegate: Item {
                    id: point

                    required property int index
                    readonly property var entry: lists.breakpoints[index] ?? ({})
                    readonly property bool paused: lists.current !== "" && String(entry.position ?? "") === lists.current
                    readonly property bool active: entry.enabled !== false

                    objectName: "bpBreakpointRow_" + index
                    width: column.width
                    height: Theme.size.listItem

                    Accessible.role: Accessible.ListItem
                    Accessible.name: String(entry.title ?? "") + " · " + String(entry.pageTitle ?? "")

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius.sm
                        color: point.paused ? Theme.colors.accentSubtle
                               : pointArea.pressed ? Theme.colors.statePress
                               : pointArea.containsMouse ? Theme.colors.stateHover : "transparent"
                    }

                    Item {
                        id: pointMark

                        x: Theme.space.sm
                        width: Theme.size.iconSmall
                        height: parent.height

                        Rectangle {
                            anchors.centerIn: parent
                            width: Theme.size.bpMemberMark + Theme.space.xxs
                            height: width
                            radius: width / 2
                            visible: !point.paused
                            color: point.active ? Theme.colors.danger : "transparent"
                            border.width: Theme.size.focusRing
                            border.color: Theme.colors.danger
                        }

                        Icon {
                            anchors.centerIn: parent
                            visible: point.paused
                            name: "pause"
                            size: Theme.size.iconSmall
                            color: Theme.colors.accentText
                        }
                    }

                    Row {
                        x: pointMark.x + pointMark.width + Theme.space.sm
                        width: point.width - x - Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.space.sm

                        Text {
                            id: pointTitle

                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, parent.width * 0.6)
                            textFormat: Text.PlainText
                            text: String(point.entry.title ?? "")
                            elide: Text.ElideRight
                            color: point.active ? Theme.colors.textPrimary : Theme.colors.textTertiary
                            font.pixelSize: Theme.type.label.size
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - pointTitle.width - parent.spacing
                            textFormat: Text.PlainText
                            text: String(point.entry.pageTitle ?? "")
                            elide: Text.ElideRight
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                        }
                    }

                    MouseArea {
                        id: pointArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: lists.breakpointChosen(String(point.entry.position ?? ""))
                    }
                }
            }

            Row {
                x: Theme.space.sm
                height: Theme.size.listItem
                visible: lists.breakpoints.length === 0
                spacing: Theme.space.sm

                Text {
                    objectName: "bpNoBreakpoints"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("No breakpoints")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }

                Keycap {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "F9"
                }
            }

            Item {
                width: column.width
                height: Theme.space.sm
            }

            Heading {
                text: qsTr("Watches")
                count: lists.watches.length
            }

            Repeater {
                model: lists.watches.length

                delegate: Item {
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
                    height: Theme.size.listItem

                    Accessible.role: Accessible.ListItem
                    Accessible.name: String(entry.label ?? "") + " · " + String(entry.title ?? "") + " · "
                                     + (known ? value : qsTr("No value"))

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius.sm
                        color: watchArea.pressed ? Theme.colors.statePress
                               : watchArea.containsMouse || drop.hovered ? Theme.colors.stateHover : "transparent"
                    }

                    MouseArea {
                        id: watchArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: lists.watchChosen(String(watch.entry.node ?? ""))
                    }

                    Icon {
                        id: watchMark

                        x: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        name: "eye"
                        size: Theme.size.iconSmall
                        color: Theme.colors.textTertiary
                    }

                    Row {
                        x: watchMark.x + watchMark.width + Theme.space.sm
                        width: valueText.x - x - Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.space.sm

                        Text {
                            id: watchLabel

                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, parent.width * 0.6)
                            textFormat: Text.PlainText
                            text: String(watch.entry.label ?? "")
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.label.size
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(0, parent.width - watchLabel.width - parent.spacing)
                            textFormat: Text.PlainText
                            text: String(watch.entry.title ?? "")
                            elide: Text.ElideRight
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                        }
                    }

                    Text {
                        id: valueText

                        objectName: "bpWatchValue_" + watch.index
                        anchors.right: drop.left
                        anchors.rightMargin: Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, watch.width / 2)
                        textFormat: Text.PlainText
                        text: watch.known ? watch.value : "—"
                        elide: Text.ElideLeft
                        horizontalAlignment: Text.AlignRight
                        color: watch.known ? Theme.colors.textPrimary : Theme.colors.textTertiary
                        font.family: Theme.type.monoFamily
                        font.pixelSize: Theme.type.caption.size
                    }

                    Button {
                        id: drop

                        objectName: "bpWatchRemove_" + watch.index
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        opacity: watchArea.containsMouse || hovered || visualFocus ? 1 : 0
                        small: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Stop watching")
                        onClicked: lists.watchRemoved(String(watch.entry.node ?? ""), String(watch.entry.pin ?? ""))
                    }
                }
            }

            Text {
                objectName: "bpNoWatches"
                x: Theme.space.sm
                height: Theme.size.listItem
                visible: lists.watches.length === 0
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                text: qsTr("No watched values")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }
        }
    }
}
