pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: panel

    property var details: ({})
    property var keyName: null
    property string problemField: ""
    property string problemText: ""
    readonly property bool empty: (details?.title ?? "") === "" && (details?.groups ?? []).length === 0

    signal fieldEdited(string name, var value)
    signal actionTriggered(string name)

    onDetailsChanged: {
        panel.problemField = ""
        panel.problemText = ""
    }

    objectName: "bpDetails"
    implicitWidth: Theme.size.workbenchSidebar
    implicitHeight: Theme.size.workbenchCode

    Accessible.role: Accessible.Pane
    Accessible.name: details?.title ?? ""

    readonly property bool scrollable: !empty && scroller.contentHeight > scroller.height + 1

    Text {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.space.xl
        visible: panel.empty
        textFormat: Text.PlainText
        text: qsTr("Select a block to see and change it here.")
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.caption.size
    }

    Flickable {
        id: scroller

        anchors.fill: parent
        visible: !panel.empty
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Column {
            id: column

            width: scroller.width

            Item {
                width: column.width
                height: headerRow.implicitHeight + 2 * Theme.space.lg

                Row {
                    id: headerRow

                    x: Theme.space.lg
                    y: Theme.space.lg
                    width: parent.width - 2 * x
                    spacing: Theme.space.md

                    Tile {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: (panel.details?.icon ?? "") !== ""
                        large: true
                        iconName: panel.details?.icon ?? ""
                        tone: BlueprintLook.tileTone(panel.details?.tone ?? "")
                    }

                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - (panel.details?.icon ? Theme.size.tileLarge + parent.spacing : 0)
                        spacing: Theme.space.xxs

                        Text {
                            objectName: "bpDetailsTitle"
                            width: parent.width
                            textFormat: Text.PlainText
                            text: panel.details?.title ?? ""
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.heading.size
                            font.weight: Theme.type.heading.weight
                        }

                        Text {
                            width: parent.width
                            visible: text !== ""
                            textFormat: Text.PlainText
                            text: panel.details?.subtitle ?? ""
                            elide: Text.ElideRight
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                        }
                    }
                }

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: Theme.size.stroke
                    color: Theme.colors.strokeSubtle
                }
            }

            Repeater {
                model: panel.details?.groups ?? []

                delegate: Column {
                    id: group

                    required property var modelData
                    required property int index

                    width: column.width

                    Rectangle {
                        visible: group.index > 0
                        width: parent.width
                        height: Theme.size.stroke
                        color: Theme.colors.strokeSubtle
                    }

                    Item {
                        width: parent.width
                        height: Theme.space.lg
                    }

                    Text {
                        objectName: "bpDetailsGroup_" + group.index
                        x: Theme.space.lg
                        width: parent.width - 2 * x
                        visible: (group.modelData.title ?? "") !== ""
                        bottomPadding: Theme.space.sm
                        textFormat: Text.PlainText
                        text: group.modelData.title ?? ""
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                        font.weight: Theme.type.micro.weight

                        Accessible.role: Accessible.Heading
                        Accessible.name: text
                    }

                    Column {
                        id: fieldColumn

                        x: Theme.space.lg
                        width: parent.width - 2 * x
                        spacing: Theme.space.md + Theme.space.xxs

                        Repeater {
                            model: group.modelData.fields ?? []

                            delegate: DetailField {
                                id: fieldItem

                                required property var modelData

                                width: fieldColumn.width
                                spec: fieldItem.modelData
                                keyName: panel.keyName
                                problem: panel.problemField === (fieldItem.spec.name ?? "")
                                         ? panel.problemText : ""
                                onEdited: value => panel.fieldEdited(fieldItem.spec.name ?? "", value)
                                onActivated: panel.actionTriggered(fieldItem.spec.name ?? "")
                            }
                        }
                    }

                    Item {
                        width: parent.width
                        height: Theme.space.lg
                    }
                }
            }
        }
    }

    Rectangle {
        id: scrollBar

        objectName: "bpDetailsScroll"
        anchors.right: parent.right
        anchors.rightMargin: Theme.space.xxs
        width: Theme.space.xxs + Theme.space.xxs
        radius: width / 2
        color: Theme.colors.textTertiary
        visible: panel.scrollable
        height: Math.max(Theme.space.xl, scroller.height * scroller.height / Math.max(1, scroller.contentHeight))
        y: scroller.y + (scroller.height - height)
           * (scroller.contentY / Math.max(1, scroller.contentHeight - scroller.height))
        opacity: Theme.fadedOpacity
    }
}
