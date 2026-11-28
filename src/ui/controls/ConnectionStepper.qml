pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: stepper

    property list<string> steps: [
        qsTr("Connect"),
        qsTr("Start the service"),
        qsTr("Handshake"),
        qsTr("Picture")
    ]
    property int current: 0
    property bool failed: false

    readonly property int count: steps.length
    readonly property bool finished: count > 0 && current >= count
    readonly property int shown: Math.max(0, Math.min(current, count - 1))
    readonly property string phase: finished ? "done" : failed ? "failed" : "current"
    readonly property string label: steps[shown] ?? ""
    readonly property color ink: phase === "done" ? Theme.colors.successText
                                 : phase === "failed" ? Theme.colors.dangerText : Theme.colors.textPrimary
    readonly property real gap: Theme.space.xs + Theme.space.xxs

    function phaseOf(index: int): string {
        if (index < current || current >= steps.length)
            return "done"
        if (index > current)
            return "pending"
        return failed ? "failed" : "current"
    }

    function segmentColor(index: int): color {
        const phase = stepper.phaseOf(index)
        return phase === "done" ? Theme.colors.success
             : phase === "failed" ? Theme.colors.danger
             : phase === "current" ? Theme.colors.accent : Theme.colors.textDisabled
    }

    implicitWidth: mark.width + stepper.gap + name.implicitWidth + stepper.gap + track.implicitWidth
    implicitHeight: Math.max(mark.height, name.implicitHeight)

    Accessible.role: Accessible.ProgressBar
    Accessible.name: stepper.count > 0 ? qsTr("%1, step %2 of %3").arg(stepper.label).arg(stepper.shown + 1).arg(stepper.count) : ""

    Item {
        id: mark

        objectName: "stepMark"
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.size.spinner
        height: Theme.size.spinner

        Spinner {
            anchors.centerIn: parent
            visible: stepper.phase === "current"
        }

        Icon {
            objectName: "stepIcon"
            anchors.centerIn: parent
            visible: stepper.phase !== "current"
            name: stepper.phase === "done" ? "okc" : "xc"
            size: Theme.size.spinner
            color: stepper.ink
        }
    }

    Text {
        id: name

        objectName: "stepName"
        anchors.left: mark.right
        anchors.leftMargin: stepper.gap
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(0, Math.min(implicitWidth, stepper.width - mark.width - track.implicitWidth - 2 * stepper.gap))
        textFormat: Text.PlainText
        text: stepper.label
        elide: Text.ElideRight
        maximumLineCount: 1
        color: stepper.ink
        font: Theme.type.tiny.font
    }

    Row {
        id: track

        objectName: "stepTrack"
        anchors.left: name.right
        anchors.leftMargin: stepper.gap
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.xxs

        Repeater {
            model: stepper.count

            delegate: Rectangle {
                required property int index

                objectName: "stepSegment"
                width: Theme.size.stepperSegment
                height: Theme.size.progress
                radius: height / 2
                color: stepper.segmentColor(index)
            }
        }
    }
}
