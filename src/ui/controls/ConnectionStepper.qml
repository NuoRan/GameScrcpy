pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Row {
    id: stepper

    property list<string> steps: [
        qsTr("Connect"),
        qsTr("Start server"),
        qsTr("Handshake"),
        qsTr("Picture ready")
    ]
    property int current: 0
    property bool failed: false

    function phaseOf(index: int): string {
        if (index < current || current >= steps.length)
            return "done"
        if (index > current)
            return "pending"
        return failed ? "failed" : "current"
    }

    spacing: Theme.space.xs + Theme.space.xxs

    Accessible.role: Accessible.ProgressBar
    Accessible.name: steps[current] ?? ""

    Repeater {
        model: stepper.steps

        delegate: Row {
            id: step

            required property string modelData
            required property int index
            readonly property string phase: stepper.phaseOf(index)
            readonly property color ink: phase === "done" ? Theme.colors.successText
                                         : phase === "failed" ? Theme.colors.dangerText
                                         : phase === "current" ? Theme.colors.textPrimary : Theme.colors.textDisabled

            spacing: Theme.space.xs + Theme.space.xxs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: step.index > 0
                textFormat: Text.PlainText
                text: "·"
                color: Theme.colors.textDisabled
                font: Theme.type.tiny.font
            }

            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs + Theme.size.stroke

                Spinner {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: step.phase === "current"
                    size: Theme.size.iconTiny
                }

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: step.phase !== "current"
                    name: step.phase === "done" ? "okc" : step.phase === "failed" ? "xc" : "dot"
                    color: step.ink
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: step.modelData
                    color: step.ink
                    font: Theme.type.tiny.font
                }
            }
        }
    }
}
