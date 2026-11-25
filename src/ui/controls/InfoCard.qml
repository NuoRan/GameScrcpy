pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme
import GameScrcpy.Icons

Column {
    id: card

    property string title
    property string kind
    property color kindColor: Theme.colors.accentText
    property color kindDot: "transparent"
    property string description
    property var inputs: []
    property var outputs: []
    property var facts: []
    property string example
    property string hint
    property string helpLabel
    property Component demo: null

    readonly property bool hasIn: inputs.length > 0
    readonly property bool hasOut: outputs.length > 0
    readonly property bool hasPins: hasIn || hasOut
    readonly property int dot: Theme.size.infoDot
    readonly property real room: Theme.size.infoCard - 2 * (Theme.space.sm + Theme.space.xxs)
    readonly property real columnRoom: (room - Theme.space.md) / 2

    signal linkActivated()

    width: room
    implicitWidth: room
    spacing: Theme.space.sm

    Loader {
        id: demoLoader

        objectName: "infoCardDemo"
        width: card.room
        height: card.demo !== null ? Theme.size.infoDemo : 0
        active: card.demo !== null
        sourceComponent: card.demo
    }

    Row {
        id: head

        width: card.room
        spacing: Theme.space.sm

        Rectangle {
            id: kindDot

            anchors.baseline: titleText.baseline
            visible: card.kindDot.a > 0
            width: card.dot
            height: width
            radius: width / 2
            color: card.kindDot
        }

        Text {
            id: kindText

            anchors.baseline: titleText.baseline
            visible: text !== ""
            textFormat: Text.PlainText
            text: card.kind
            color: card.kindColor
            font.pixelSize: Theme.type.micro.size
            font.weight: Theme.type.micro.weight
        }

        Text {
            id: titleText

            width: head.width - (kindText.visible ? kindText.width + head.spacing : 0)
                   - (kindDot.visible ? kindDot.width + head.spacing : 0)
            textFormat: Text.PlainText
            text: card.title
            wrapMode: Text.Wrap
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.label.size
            font.weight: Font.DemiBold
        }
    }

    Text {
        objectName: "infoCardText"
        width: card.room
        visible: text !== ""
        textFormat: Text.PlainText
        text: card.description
        wrapMode: Text.Wrap
        lineHeight: Theme.type.caption.lineHeight
        lineHeightMode: Text.FixedHeight
        color: Theme.colors.textSecondary
        font.pixelSize: Theme.type.caption.size
    }

    Row {
        id: pins

        width: card.room
        visible: card.hasPins
        spacing: Theme.space.md

        Column {
            objectName: "infoCardInputs"
            width: card.columnRoom
            spacing: Theme.space.xxs

            Text {
                textFormat: Text.PlainText
                text: qsTr("Inputs")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.micro.size
                font.weight: Theme.type.micro.weight
            }

            Repeater {
                model: card.inputs

                delegate: PinLine {}
            }

            Text {
                visible: !card.hasIn
                textFormat: Text.PlainText
                text: qsTr("None")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }
        }

        Column {
            objectName: "infoCardOutputs"
            width: card.columnRoom
            spacing: Theme.space.xxs

            Text {
                textFormat: Text.PlainText
                text: qsTr("Outputs")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.micro.size
                font.weight: Theme.type.micro.weight
            }

            Repeater {
                model: card.outputs

                delegate: PinLine {}
            }

            Text {
                visible: !card.hasOut
                textFormat: Text.PlainText
                text: qsTr("None")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }
        }
    }

    Column {
        id: facts

        width: card.room
        visible: card.facts.length > 0
        spacing: Theme.space.xxs

        Repeater {
            model: card.facts

            delegate: Row {
                id: factRow

                required property var modelData

                width: facts.width
                spacing: Theme.space.sm

                Text {
                    textFormat: Text.PlainText
                    text: String(factRow.modelData.label ?? "")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }

                Text {
                    width: factRow.width - x
                    textFormat: Text.PlainText
                    text: String(factRow.modelData.value ?? "")
                    elide: Text.ElideRight
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                }
            }
        }
    }

    Text {
        objectName: "infoCardExample"
        width: card.room
        visible: text !== ""
        textFormat: Text.PlainText
        text: qsTr("For example: %1").arg(card.example)
        wrapMode: Text.Wrap
        lineHeight: Theme.type.caption.lineHeight
        lineHeightMode: Text.FixedHeight
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.caption.size
    }

    Rectangle {
        width: card.room
        height: Theme.size.stroke
        visible: foot.visible
        color: Theme.colors.strokeSubtle
    }

    Row {
        id: foot

        width: card.room
        visible: card.hint !== "" || card.helpLabel !== ""
        spacing: Theme.space.sm

        Text {
            id: hintText

            width: foot.width - (help.visible ? help.width + foot.spacing : 0)
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: card.hint
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }

        Row {
            id: help

            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xxs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: card.helpLabel !== ""
                textFormat: Text.PlainText
                text: card.helpLabel
                color: Theme.colors.accentText
                font.pixelSize: Theme.type.caption.size
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: card.helpLabel !== ""
                name: "chevron-right"
                size: Theme.size.iconSmall - Theme.space.xs
                color: Theme.colors.accentText
                rotation: -45
            }

            TapHandler {
                enabled: card.helpLabel !== ""
                onTapped: card.linkActivated()
            }
        }
    }

    component PinLine: Row {
        id: line

        required property var modelData

        readonly property bool exec: String(line.modelData.type ?? "") === "exec"

        width: card.columnRoom
        spacing: Theme.space.xs + Theme.space.xxs

        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: card.dot
            height: card.dot

            Rectangle {
                anchors.centerIn: parent
                visible: !line.exec
                width: card.dot
                height: width
                radius: width / 2
                color: line.modelData.color ?? Theme.colors.bpAny
            }

            Shape {
                visible: line.exec
                width: Theme.size.bpExecWidth
                height: Theme.size.bpExecHeight
                anchors.centerIn: parent
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: Theme.colors.bpExec
                    strokeWidth: Theme.size.stroke
                    fillColor: "transparent"
                    joinStyle: ShapePath.RoundJoin
                    startX: Theme.size.stroke / 2
                    startY: Theme.size.stroke / 2

                    PathLine {
                        x: Theme.size.bpExecWidth - Theme.size.stroke / 2
                        y: Theme.size.bpExecHeight / 2
                    }
                    PathLine {
                        x: Theme.size.stroke / 2
                        y: Theme.size.bpExecHeight - Theme.size.stroke / 2
                    }
                    PathLine {
                        x: Theme.size.stroke / 2
                        y: Theme.size.stroke / 2
                    }
                }
            }
        }

        Text {
            width: line.width - card.dot - line.spacing - (typeText.visible ? typeText.width + line.spacing : 0)
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: String(line.modelData.name ?? "")
            elide: Text.ElideRight
            color: Theme.colors.textSecondary
            font.pixelSize: Theme.type.caption.size
        }

        Text {
            id: typeText

            readonly property string shown: String(line.modelData.typeName ?? "")

            visible: shown !== ""
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: shown
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }
    }
}