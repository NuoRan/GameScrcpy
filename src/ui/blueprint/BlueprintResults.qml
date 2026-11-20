pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

T.Popup {
    id: panel

    property var results: []

    signal nodeChosen(string node)

    objectName: "bpResults"
    width: Theme.size.dialogWidth
    padding: Theme.space.md
    modal: false
    dim: false
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    implicitHeight: Math.min(Theme.size.bpPickerList + header.height,
                             header.height + body.implicitHeight + 2 * Theme.space.md)

    background: PopupSurface {}

    contentItem: Column {
        spacing: 0

        Item {
            id: header

            width: Theme.size.dialogWidth - 2 * Theme.space.md
            height: Theme.size.bpItem

            Text {
                objectName: "bpResultsTitle"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("Compile results")
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.label.size
                font.weight: Font.DemiBold
            }

            Button {
                objectName: "bpResultsClose"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                tone: "ghost"
                small: true
                iconName: "x"
                description: qsTr("Close")
                focusPolicy: Qt.NoFocus
                onClicked: panel.close()
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: Theme.size.stroke
                color: Theme.colors.strokeSubtle
            }
        }

        Flickable {
            id: scroller

            width: header.width
            height: Math.min(Theme.size.bpPickerList, body.implicitHeight)
            contentHeight: body.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            Column {
                id: body

                width: scroller.width

                Text {
                    objectName: "bpResultsEmpty"
                    width: parent.width
                    topPadding: Theme.space.lg
                    bottomPadding: Theme.space.lg
                    visible: (panel.results ?? []).length === 0
                    textFormat: Text.PlainText
                    text: qsTr("No problems found.")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }

                Repeater {
                    model: panel.results ?? []

                    delegate: Item {
                        id: row

                        required property var modelData
                        required property int index
                        readonly property bool failed: (modelData.severity ?? "") === "error"

                        objectName: "bpResult_" + index
                        width: body.width
                        height: Math.max(Theme.size.bpItem * 2, rowText.implicitHeight + 2 * Theme.space.xs)

                        Accessible.role: Accessible.ListItem
                        Accessible.name: (row.modelData.title ?? "") + " · " + (row.modelData.text ?? "")

                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.radius.sm
                            color: rowArea.containsMouse ? Theme.colors.stateHover : "transparent"
                        }

                        MouseArea {
                            id: rowArea

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                const node = row.modelData.node ?? ""
                                panel.close()
                                if (node !== "")
                                    panel.nodeChosen(node)
                            }
                        }

                        Icon {
                            id: rowIcon

                            x: Theme.space.xs
                            y: Theme.space.sm + Theme.space.xxs
                            name: row.failed ? "circle-x" : "triangle-alert"
                            size: Theme.size.iconSmall
                            color: row.failed ? Theme.colors.dangerText : Theme.colors.warningText
                        }

                        Column {
                            id: rowText

                            x: rowIcon.x + rowIcon.width + Theme.space.sm
                            y: Theme.space.sm
                            width: parent.width - x - Theme.space.xs
                            spacing: Theme.space.xxs

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: {
                                    const title = row.modelData.title ?? ""
                                    const code = row.modelData.code ?? ""
                                    return code !== "" && title !== "" ? title + " · " + code : title !== "" ? title : code
                                }
                                visible: text !== ""
                                elide: Text.ElideRight
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.caption.size
                                font.weight: Font.Medium
                            }

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: row.modelData.text ?? ""
                                wrapMode: Text.Wrap
                                color: Theme.colors.textSecondary
                                font.pixelSize: Theme.type.caption.size
                            }
                        }
                    }
                }
            }
        }
    }
}
