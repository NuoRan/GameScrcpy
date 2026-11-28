pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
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
    implicitWidth: Theme.size.workbenchRight
    implicitHeight: column.implicitHeight

    Accessible.role: Accessible.Pane
    Accessible.name: details?.title ?? ""

    Text {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.space.xl
        visible: panel.empty
        textFormat: Text.PlainText
        text: qsTr("Select a block to see and change it here.")
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.colors.textTertiary
        font: Theme.type.small.font
    }

    Flickable {
        id: scroller

        anchors.fill: parent
        visible: !panel.empty
        contentHeight: column.implicitHeight + Theme.space.lg
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {
            objectName: "bpDetailsScroll"
        }

        Column {
            id: column

            width: scroller.width

            Item {
                width: column.width
                height: Theme.space.md + Math.max(titleText.implicitHeight, tag.height) + Theme.space.sm - Theme.space.xxs
                        + ((panel.details?.subtitle ?? "") !== "" ? subtitleText.implicitHeight : 0)

                Text {
                    id: titleText

                    objectName: "bpDetailsTitle"
                    x: Theme.space.md + Theme.space.xxs
                    y: Theme.space.md
                    width: Math.min(implicitWidth, parent.width - 2 * x - ((panel.details?.tag ?? "") !== "" ? tag.width + Theme.space.sm : 0))
                    textFormat: Text.PlainText
                    text: panel.details?.title ?? ""
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }

                Chip {
                    id: tag

                    objectName: "bpDetailsTag"
                    x: titleText.x + titleText.width + Theme.space.sm
                    anchors.verticalCenter: titleText.verticalCenter
                    visible: text !== ""
                    tone: panel.details?.tagTone ?? "ok"
                    text: panel.details?.tag ?? ""
                }

                Text {
                    id: subtitleText

                    x: titleText.x
                    y: titleText.y + titleText.height + Theme.space.xxs
                    width: parent.width - 2 * x
                    visible: text !== ""
                    textFormat: Text.PlainText
                    text: panel.details?.subtitle ?? ""
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }

            Repeater {
                model: panel.details?.groups ?? []

                delegate: Column {
                    id: group

                    required property var modelData
                    required property int index

                    width: column.width
                    topPadding: group.index > 0 ? Theme.space.sm : 0

                    Rectangle {
                        visible: group.index > 0
                        x: Theme.space.md + Theme.space.xxs
                        width: parent.width - 2 * x
                        height: Theme.size.stroke
                        color: Theme.glass.divider
                    }

                    Text {
                        objectName: "bpDetailsGroup_" + group.index
                        x: Theme.space.md + Theme.space.xxs
                        width: parent.width - 2 * x
                        visible: (group.modelData.title ?? "") !== ""
                        topPadding: Theme.space.md
                        bottomPadding: Theme.space.sm - Theme.space.xxs
                        textFormat: Text.PlainText
                        text: group.modelData.title ?? ""
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font: Theme.type.micro.font

                        Accessible.role: Accessible.Heading
                        Accessible.name: text
                    }

                    Column {
                        id: fieldColumn

                        x: Theme.space.lg
                        width: parent.width - 2 * x
                        topPadding: (group.modelData.title ?? "") !== "" ? 0 : Theme.space.md
                        bottomPadding: Theme.space.sm
                        spacing: Theme.space.md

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
                }
            }
        }
    }
}
