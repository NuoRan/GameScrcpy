import QtQuick
import GameScrcpy.Theme

Rectangle {
    id: stat

    property string value
    property string unit
    property string label
    property var points: []
    property color lineColor: Theme.colors.accent

    implicitWidth: Math.max(figure.implicitWidth, caption.implicitWidth) + 2 * Theme.space.md
    implicitHeight: column.implicitHeight + Theme.space.md - Theme.space.xxs + Theme.space.sm
    radius: Theme.radius.stat
    color: Theme.glass.well
    border.width: Theme.size.stroke
    border.color: Theme.glass.wellStroke

    Accessible.role: Accessible.StaticText
    Accessible.name: stat.label + " " + stat.value + (stat.unit !== "" ? " " + stat.unit : "")

    Column {
        id: column

        x: Theme.space.md
        y: Theme.space.md - Theme.space.xxs
        width: stat.width - 2 * Theme.space.md
        spacing: Theme.size.stroke

        Row {
            id: figure

            spacing: Theme.space.xxs + Theme.size.stroke

            Text {
                textFormat: Text.PlainText
                text: stat.value
                color: Theme.colors.textPrimary
                font: Theme.type.stat.figures
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.type.stat.lineHeight
            }

            Text {
                anchors.baseline: parent.children[0].baseline
                visible: stat.unit !== ""
                textFormat: Text.PlainText
                text: stat.unit
                color: Theme.colors.textTertiary
                font: Theme.type.capMedium.font
            }
        }

        Text {
            id: caption

            width: parent.width
            textFormat: Text.PlainText
            text: stat.label
            color: Theme.colors.textTertiary
            font: Theme.type.tiny.font
            elide: Text.ElideRight
        }

        Item {
            width: parent.width
            height: stat.points.length > 1 ? Theme.space.xxs + Theme.size.stroke + Theme.size.sparkline : 0
            visible: stat.points.length > 1

            Sparkline {
                y: Theme.space.xxs + Theme.size.stroke
                width: parent.width
                values: stat.points
                color: stat.lineColor
            }
        }
    }
}
