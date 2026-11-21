pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Rectangle {
    id: panel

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
    radius: Theme.radius.lg
    color: Theme.colors.bgElevated
    border.width: Theme.size.stroke
    border.color: Theme.colors.strokeDefault
    clip: true

    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Breakpoints and watched values")

    Flickable {
        id: scroller

        anchors.fill: parent
        anchors.margins: Theme.space.sm
        contentWidth: width
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Column {
            id: column

            width: scroller.width
            spacing: Theme.space.xxs

            Item {
                width: column.width
                height: Theme.size.bpSection

                Text {
                    x: Theme.space.xs
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Breakpoints")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
                }

                Button {
                    objectName: "bpClearBreakpoints"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "ghost"
                    text: qsTr("Remove all")
                    enabled: panel.breakpoints.length > 0
                    onClicked: panel.breakpointsCleared()
                }
            }

            Repeater {
                model: panel.breakpoints

                delegate: Rectangle {
                    id: point

                    required property var modelData
                    required property int index
                    readonly property bool here: String(modelData.position ?? "") === panel.current

                    objectName: "bpBreakpointRow_" + point.index
                    width: column.width
                    height: Theme.size.menuItem
                    radius: Theme.radius.sm
                    color: point.here ? Theme.colors.accentSubtle
                                      : pointArea.containsMouse ? Theme.colors.stateHover : "transparent"

                    Accessible.role: Accessible.ListItem
                    Accessible.name: String(modelData.title ?? modelData.position ?? "")
                    Accessible.selected: point.here

                    MouseArea {
                        id: pointArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: panel.breakpointChosen(String(point.modelData.position ?? ""))
                    }

                    Rectangle {
                        id: pointDot

                        x: Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.size.pillDot
                        height: width
                        radius: width / 2
                        color: point.modelData.enabled === true ? Theme.colors.danger : "transparent"
                        border.width: Theme.size.stroke
                        border.color: Theme.colors.danger
                    }

                    Text {
                        anchors.left: pointDot.right
                        anchors.leftMargin: Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, parent.width - x - pointPlace.width - 2 * Theme.space.xs)
                        textFormat: Text.PlainText
                        text: (point.modelData.title ?? "") !== "" ? point.modelData.title
                                                                   : String(point.modelData.position ?? "")
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.caption.size
                    }

                    Text {
                        id: pointPlace

                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width / 3)
                        textFormat: Text.PlainText
                        text: String(point.modelData.pageTitle ?? "")
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                    }
                }
            }

            Text {
                objectName: "bpNoBreakpoints"
                visible: panel.breakpoints.length === 0
                width: parent.width
                leftPadding: Theme.space.xs
                topPadding: Theme.space.xxs
                bottomPadding: Theme.space.sm
                textFormat: Text.PlainText
                text: qsTr("No breakpoints")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }

            Rectangle {
                width: parent.width
                height: Theme.size.stroke
                color: Theme.colors.strokeSubtle
            }

            Item {
                width: column.width
                height: Theme.size.bpSection

                Text {
                    x: Theme.space.xs
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Watches")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
                }
            }

            Repeater {
                model: panel.watches

                delegate: Rectangle {
                    id: watch

                    required property var modelData
                    required property int index

                    objectName: "bpWatchRow_" + watch.index
                    width: column.width
                    height: Theme.size.menuItem
                    radius: Theme.radius.sm
                    color: watchArea.containsMouse ? Theme.colors.stateHover : "transparent"

                    Accessible.role: Accessible.ListItem
                    Accessible.name: String(modelData.title ?? "") + " " + String(modelData.label ?? "")

                    MouseArea {
                        id: watchArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: panel.watchChosen(String(watch.modelData.node ?? ""))
                    }

                    Text {
                        x: Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, parent.width - valueText.width - drop.width - 3 * Theme.space.xs)
                        textFormat: Text.PlainText
                        text: {
                            const title = String(watch.modelData.title ?? "")
                            const label = String(watch.modelData.label ?? "")
                            return title !== "" && title !== label ? title + " · " + label : label
                        }
                        elide: Text.ElideRight
                        color: watch.modelData.valid === false ? Theme.colors.textDisabled : Theme.colors.textPrimary
                        font.pixelSize: Theme.type.caption.size
                    }

                    Text {
                        id: valueText

                        objectName: "bpWatchValue_" + watch.index
                        anchors.right: drop.left
                        anchors.rightMargin: Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: {
                            const shown = panel.values[String(watch.modelData.key ?? "")]
                            return shown === undefined || shown === null || shown === "" ? "\u2014" : String(shown)
                        }
                        color: Theme.colors.textSecondary
                        font.family: Theme.type.monoFamily
                        font.pixelSize: Theme.type.micro.size
                    }

                    Button {
                        id: drop

                        objectName: "bpWatchRemove_" + watch.index
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space.xxs
                        anchors.verticalCenter: parent.verticalCenter
                        small: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Stop watching")
                        onClicked: panel.watchRemoved(String(watch.modelData.node ?? ""),
                                                      String(watch.modelData.pin ?? ""))
                    }
                }
            }

            Text {
                objectName: "bpNoWatches"
                visible: panel.watches.length === 0
                width: parent.width
                leftPadding: Theme.space.xs
                topPadding: Theme.space.xxs
                bottomPadding: Theme.space.sm
                textFormat: Text.PlainText
                text: qsTr("Watch a pin from its right-click menu")
                wrapMode: Text.Wrap
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }
        }
    }
}
