pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Item {
    id: view

    property var wheel: ({})
    property rect picture
    readonly property var cells: wheel.cells ?? []
    readonly property int pointed: wheel.cell ?? -1
    readonly property real diameter: Theme.size.actionWheel
    readonly property real centre: diameter / 2
    readonly property real outer: Theme.size.actionWheelRadius
    readonly property real hub: Theme.size.actionWheelHub
    readonly property real gap: Theme.size.actionWheelGap * Math.PI / 180

    objectName: "actionWheel"
    visible: wheel.open === true && cells.length >= 2
    x: picture.x + picture.width / 2 - centre
    y: picture.y + picture.height / 2 - centre
    width: diameter
    height: diameter

    Shadows {
        anchors.fill: parent
        radius: view.centre
        specs: Theme.glass.wheelShadow
    }

    Rectangle {
        anchors.fill: parent
        radius: view.centre
        color: Theme.glass.wheel
        border.width: Theme.size.stroke
        border.color: Theme.glass.wheelEdge
    }

    Repeater {
        model: view.cells.length

        delegate: Shape {
            id: slice

            required property int index
            readonly property real step: 2 * Math.PI / view.cells.length
            readonly property real from: -Math.PI / 2 + (index - 0.5) * step + view.gap
            readonly property real to: -Math.PI / 2 + (index + 0.5) * step - view.gap
            readonly property bool chosen: index === view.pointed

            objectName: "wheelSlice"
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                fillColor: slice.chosen ? Theme.colors.accentLine : Theme.glass.wheelSlice
                strokeColor: Theme.glass.wheelSliceEdge
                strokeWidth: Theme.size.stroke
                startX: view.centre
                startY: view.centre

                PathLine {
                    x: view.centre + view.outer * Math.cos(slice.from)
                    y: view.centre + view.outer * Math.sin(slice.from)
                }

                PathArc {
                    x: view.centre + view.outer * Math.cos(slice.to)
                    y: view.centre + view.outer * Math.sin(slice.to)
                    radiusX: view.outer
                    radiusY: view.outer
                }

                PathLine {
                    x: view.centre
                    y: view.centre
                }
            }
        }
    }

    Repeater {
        model: view.cells.length

        delegate: Text {
            id: label

            required property int index
            readonly property var cell: view.cells[index] ?? ({})
            readonly property bool empty: (cell.name ?? "") === "" && (cell.action ?? "none") === "none"
            readonly property real angle: -Math.PI / 2 + index * 2 * Math.PI / view.cells.length
            readonly property real reach: (view.outer + view.hub) / 2

            objectName: "wheelLabel"
            width: view.outer - view.hub
            x: view.centre + reach * Math.cos(angle) - width / 2
            y: view.centre + reach * Math.sin(angle) - height / 2
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: (cell.name ?? "") !== "" ? cell.name : empty ? "" : qsTr("Cell %1").arg(index + 1)
            color: Theme.glass.onPictureText
            font: Theme.type.tinyMedium.font
        }
    }

    Rectangle {
        objectName: "wheelHub"
        anchors.centerIn: parent
        width: 2 * view.hub
        height: width
        radius: width / 2
        color: Theme.glass.wheelHub
        border.width: Theme.size.stroke
        border.color: Theme.glass.wheelHubEdge
        Accessible.role: Accessible.StaticText
        Accessible.name: view.pointed >= 0 ? qsTr("Let go to run") : qsTr("Move to choose")

        Icon {
            anchors.centerIn: parent
            name: "wheel"
            color: Theme.glass.onPictureText
        }
    }
}
