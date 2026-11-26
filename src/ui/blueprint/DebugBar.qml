pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Item {
    id: bar

    property bool running: false
    property bool paused: false
    property string pausedTitle: ""
    property string problem: ""
    property int othersPaused: 0
    property bool shortcutsEnabled: true

    signal continueClicked()
    signal stepOverClicked()
    signal stepIntoClicked()
    signal stepOutClicked()
    signal stopClicked()

    objectName: "bpDebugBar"
    implicitWidth: row.implicitWidth + Theme.space.md + Theme.space.xxs + Theme.space.sm - Theme.space.xxs
    implicitHeight: Theme.size.canvasTools
    width: implicitWidth
    height: implicitHeight

    Accessible.role: Accessible.ToolBar
    Accessible.name: stateText.text

    GlassPanel {
        anchors.fill: parent
        visible: bar.running || bar.paused
        level: GlassPanel.Thick
        radius: height / 2
    }

    Row {
        id: row

        x: Theme.space.md + Theme.space.xxs
        anchors.verticalCenter: parent.verticalCenter
        height: Theme.size.toolButton
        spacing: Theme.space.sm - Theme.space.xxs
        visible: bar.running || bar.paused

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.size.bpMemberMark
            height: width
            radius: width / 2
            color: bar.paused || bar.problem !== "" ? Theme.colors.warning : Theme.colors.accent
        }

        Text {
            id: stateText

            objectName: "bpDebugState"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Theme.size.debugTitle)
            textFormat: Text.PlainText
            elide: Text.ElideRight
            text: bar.problem !== "" ? qsTr("Breakpoints off")
                                     : bar.paused ? (bar.pausedTitle !== "" ? qsTr("Paused · %1").arg(bar.pausedTitle) : qsTr("Paused"))
                                                  : qsTr("Debugging")
            color: Theme.colors.textPrimary
            font: Theme.type.label.font
        }

        Text {
            objectName: "bpDebugProblem"
            anchors.verticalCenter: parent.verticalCenter
            visible: bar.problem !== ""
            width: Math.min(implicitWidth, Theme.size.debugTitle)
            textFormat: Text.PlainText
            elide: Text.ElideRight
            text: bar.problem
            color: Theme.colors.warningText
            font: Theme.type.cap.font
        }

        Chip {
            objectName: "bpOthersPaused"
            anchors.verticalCenter: parent.verticalCenter
            visible: bar.othersPaused > 0
            iconName: "pause"
            text: qsTr("%n other task(s) paused", "", bar.othersPaused)
        }

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.size.stroke
            height: Theme.size.toolbarSeparator
            color: Theme.glass.divider
        }

        Button {
            objectName: "bpContinue"
            anchors.verticalCenter: parent.verticalCenter
            visible: bar.paused
            tiny: true
            tone: "primary"
            iconName: "play"
            text: qsTr("Continue")
            toolTip: qsTr("Continue")
            shortcut: "F5"
            onClicked: bar.continueClicked()
        }

        ToolbarButton {
            objectName: "bpStepOver"
            anchors.verticalCenter: parent.verticalCenter
            visible: bar.paused
            iconName: "step"
            text: qsTr("Run this block and stop at the next one")
            shortcut: "F10"
            onClicked: bar.stepOverClicked()
        }

        ToolbarButton {
            objectName: "bpStepInto"
            anchors.verticalCenter: parent.verticalCenter
            visible: bar.paused
            iconName: "step-into"
            text: qsTr("Go into the function this block calls")
            shortcut: "F11"
            onClicked: bar.stepIntoClicked()
        }

        ToolbarButton {
            objectName: "bpStepOut"
            anchors.verticalCenter: parent.verticalCenter
            visible: bar.paused
            iconName: "go-up"
            text: qsTr("Run to the end of this function")
            shortcut: "Shift+F11"
            onClicked: bar.stepOutClicked()
        }

        ToolbarButton {
            objectName: "bpStopTask"
            anchors.verticalCenter: parent.verticalCenter
            iconName: "stop"
            text: qsTr("Stop debugging")
            onClicked: bar.stopClicked()
        }
    }

    Shortcut {
        sequence: "F5"
        enabled: bar.shortcutsEnabled && bar.paused
        onActivated: bar.continueClicked()
    }

    Shortcut {
        sequence: "F10"
        enabled: bar.shortcutsEnabled && bar.paused
        onActivated: bar.stepOverClicked()
    }

    Shortcut {
        sequence: "F11"
        enabled: bar.shortcutsEnabled && bar.paused
        onActivated: bar.stepIntoClicked()
    }

    Shortcut {
        sequence: "Shift+F11"
        enabled: bar.shortcutsEnabled && bar.paused
        onActivated: bar.stepOutClicked()
    }
}
