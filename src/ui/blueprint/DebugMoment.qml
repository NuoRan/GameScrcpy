pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Item {
    id: moment

    property string title: ""
    property string subtitle: ""
    property url frame: ""
    property var boxes: []
    property string result: ""
    property var variables: []
    property var stack: []

    signal stackChosen(int index)

    objectName: "bpMoment"
    implicitWidth: Theme.size.workbenchRight
    implicitHeight: column.implicitHeight

    Accessible.role: Accessible.Pane
    Accessible.name: title

    component SmallHead: Text {
        topPadding: Theme.space.md
        bottomPadding: Theme.space.xs
        textFormat: Text.PlainText
        color: Theme.colors.textTertiary
        font: Theme.type.micro.font
    }

    Flickable {
        id: scroller

        anchors.fill: parent
        contentHeight: column.implicitHeight + Theme.space.lg
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: column

            x: Theme.space.md + Theme.space.xxs
            width: scroller.width - 2 * x

            Text {
                objectName: "bpMomentTitle"
                width: parent.width
                topPadding: Theme.space.md
                bottomPadding: Theme.space.sm - Theme.space.xxs
                textFormat: Text.PlainText
                text: moment.title
                elide: Text.ElideRight
                color: Theme.colors.textPrimary
                font: Theme.type.head.font
            }

            Text {
                width: parent.width
                visible: text !== ""
                textFormat: Text.PlainText
                text: moment.subtitle
                elide: Text.ElideRight
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Item {
                width: parent.width
                height: Theme.size.runPicture + Theme.space.sm

                Rectangle {
                    id: picture

                    objectName: "bpMomentPicture"
                    y: Theme.space.sm
                    width: parent.width
                    height: Theme.size.runPicture
                    radius: Theme.radius.thumb
                    color: Theme.colors.videoBackdrop
                    clip: true

                    Image {
                        id: shot

                        anchors.fill: parent
                        visible: moment.frame.toString() !== ""
                        source: moment.frame
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        retainWhileLoading: true
                        smooth: true
                    }

                    Icon {
                        anchors.centerIn: parent
                        visible: moment.frame.toString() === ""
                        name: "image"
                        size: Theme.size.iconLarge
                        color: Theme.colors.textDisabled
                    }

                    Item {
                        id: painted

                        x: (shot.width - shot.paintedWidth) / 2
                        y: (shot.height - shot.paintedHeight) / 2
                        width: shot.paintedWidth
                        height: shot.paintedHeight
                        visible: shot.visible

                        Repeater {
                            model: moment.boxes ?? []

                            delegate: Rectangle {
                                id: box

                                required property var modelData
                                readonly property color tone: BlueprintLook.statusColor(modelData.tone ?? "")

                                x: (modelData.x ?? 0) * painted.width
                                y: (modelData.y ?? 0) * painted.height
                                width: (modelData.w ?? 0) * painted.width
                                height: (modelData.h ?? 0) * painted.height
                                radius: Theme.radius.xs
                                color: "transparent"
                                border.width: Theme.size.focusRing
                                border.color: box.tone

                                Chip {
                                    visible: (box.modelData.text ?? "") !== ""
                                    y: box.y >= height + Theme.space.xxs ? -height - Theme.space.xxs : box.height + Theme.space.xxs
                                    onPicture: true
                                    text: box.modelData.text ?? ""
                                }
                            }
                        }
                    }
                }
            }

            Text {
                objectName: "bpMomentResult"
                width: parent.width
                visible: moment.result !== ""
                topPadding: Theme.space.sm
                textFormat: Text.PlainText
                text: moment.result
                wrapMode: Text.Wrap
                color: Theme.colors.textSecondary
                font: Theme.type.cap.font
            }

            SmallHead {
                visible: (moment.variables ?? []).length > 0
                text: qsTr("Variables")
            }

            Repeater {
                model: moment.variables ?? []

                delegate: Item {
                    id: variable

                    required property var modelData

                    width: column.width
                    height: Theme.size.bpKvRow

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - variableValue.width - Theme.space.sm
                        textFormat: Text.PlainText
                        text: variable.modelData.name ?? ""
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.small.font
                    }

                    Text {
                        id: variableValue

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width / 2)
                        horizontalAlignment: Text.AlignRight
                        textFormat: Text.PlainText
                        text: variable.modelData.value ?? ""
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.mono.font
                    }
                }
            }

            SmallHead {
                visible: (moment.stack ?? []).length > 0
                text: qsTr("Call stack")
            }

            Repeater {
                model: moment.stack ?? []

                delegate: ListRow {
                    id: entry

                    required property var modelData
                    required property int index

                    objectName: "bpStack_" + entry.index
                    width: column.width
                    height: Theme.size.outlineRow
                    current: entry.modelData.current === true
                    iconName: "cr"
                    iconColor: Theme.colors.textTertiary
                    text: entry.modelData.title ?? ""
                    detail: entry.modelData.place ?? ""
                    font: Theme.type.cap.font
                    Accessible.name: (entry.modelData.title ?? "") + " " + (entry.modelData.place ?? "")
                    onClicked: moment.stackChosen(entry.index)
                }
            }
        }
    }
}
