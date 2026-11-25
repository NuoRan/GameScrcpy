pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: row

    required property string commandId
    required property string title
    required property var keys
    required property string defaultText
    required property string defaultPortable
    required property bool custom
    required property bool conflicted
    property bool divider: false
    property bool capturing: false
    property string pending: ""
    property string removed: ""
    readonly property var taken: pending === "" ? [] : Commands.conflicts(commandId, pending)
    readonly property var shown: pending !== "" ? Commands.keyCapsOf(pending) : keys
    readonly property int inset: Theme.space.lg + Theme.space.xxs
    readonly property string warning: taken.length > 0
                                        ? qsTr("Also used by “%1”. Using it here removes it there.").arg(taken.join("”, “"))
                                        : ""
    readonly property string message: warning !== "" ? warning
                                      : removed !== "" ? removed
                                      : !capturing && conflicted ? qsTr("Not in effect: another command uses these keys.")
                                                                 : ""
    readonly property bool globalEligible: GlobalHotkeys.allowed(commandId)
    property bool globalOn: false
    property string globalProblem: ""
    readonly property string globalMessage: globalProblem !== "" ? globalProblem
                                        : globalOn && !capturing ? qsTr("Works even when GameScrcpy is not in front.")
                                                                 : ""
    readonly property string shownMessage: message !== "" ? message : globalMessage
    readonly property string spokenTitle: shown.length > 0 ? qsTr("%1 · %2").arg(title).arg(shown.join(" "))
                                                          : qsTr("%1 · Not set").arg(title)

    Accessible.role: Accessible.Grouping
    Accessible.name: spokenTitle
    Accessible.description: shownMessage

    function begin() {
        capturing = true
        capture.forceActiveFocus(Qt.OtherFocusReason)
    }

    function syncGlobal() {
        if (!globalEligible) {
            globalOn = false
            globalProblem = ""
            return
        }
        globalOn = GlobalHotkeys.keyOf(commandId) !== ""
        globalProblem = GlobalHotkeys.problemOf(commandId)
    }

    function followShortcut() {
        if (globalOn)
            GlobalHotkeys.setKey(commandId, Commands.shortcutOf(commandId))
    }

    Component.onCompleted: syncGlobal()

    Connections {
        target: GlobalHotkeys

        function onChanged() {
            row.syncGlobal()
        }
    }

    Connections {
        target: Commands

        function onShortcutsChanged() {
            row.followShortcut()
        }
    }

    function finish() {
        capturing = false
        pending = ""
    }

    function take(keys: string) {
        if (Commands.conflicts(commandId, keys).length > 0) {
            pending = keys
            return
        }
        finish()
        apply(Commands.setShortcut(commandId, keys))
    }

    function confirm() {
        const keys = pending
        finish()
        apply(Commands.setShortcut(commandId, keys))
    }

    function apply(taken: var) {
        row.removed = taken.length > 0 ? qsTr("Its keys no longer work in “%1”.").arg(taken.join("”, “")) : ""
    }

    function restore() {
        if (defaultPortable !== "" && Commands.conflicts(commandId, defaultPortable).length > 0) {
            capturing = true
            pending = defaultPortable
            return
        }
        Commands.resetShortcut(commandId)
    }

    implicitWidth: inset + titleText.implicitWidth + Theme.space.xxl + trailing.implicitWidth + inset
    implicitHeight: Math.max(texts.implicitHeight, trailing.implicitHeight) + 2 * (Theme.space.md + Theme.space.xxs)

    KeyCapture {
        id: capture

        anchors.fill: parent
        enabled: row.capturing && row.pending === ""
        recordsEscape: true
        recordsMouse: true
        onCaptured: keys => row.take(keys)
        onCancelled: row.finish()
        onCleared: {
            row.finish()
            Commands.setShortcut(row.commandId, "")
        }
        onActiveFocusChanged: {
            if (!activeFocus && row.pending === "")
                row.capturing = false
        }
    }

    Rectangle {
        visible: row.divider
        x: row.inset
        width: row.width - 2 * row.inset
        height: Theme.size.stroke
        color: Theme.colors.strokeSubtle
    }

    Column {
        id: texts

        anchors.left: parent.left
        anchors.right: trailing.left
        anchors.leftMargin: row.inset
        anchors.rightMargin: Theme.space.xxl
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.xxs

        Row {
            width: parent.width
            spacing: Theme.space.sm + Theme.space.xxs

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: Commands.icon(row.commandId)
                size: Theme.size.iconSmall
                color: Theme.colors.textTertiary
            }

            Text {
                id: titleText

                width: parent.width - Theme.size.iconSmall - parent.spacing
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: row.title
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.body.size
                font.weight: Font.Medium
            }
        }

        Text {
            readonly property string message: row.shownMessage

            visible: message !== ""
            width: parent.width
            textFormat: Text.PlainText
            text: message
            color: row.globalProblem !== "" ? Theme.colors.warningText : Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
            wrapMode: Text.Wrap
        }
    }

    RowLayout {
        id: trailing

        anchors.right: parent.right
        anchors.rightMargin: row.inset
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.sm

        Checkbox {
            objectName: "globalShortcut"
            visible: row.globalEligible && !row.capturing && row.keys.length > 0
            checkState: row.globalOn ? Qt.Checked : Qt.Unchecked
            text: qsTr("Global")
            Accessible.description: row.title
            onToggled: checked => {
                if (checked)
                    GlobalHotkeys.setKey(row.commandId, Commands.shortcutOf(row.commandId))
                else
                    GlobalHotkeys.clearKey(row.commandId)
                row.syncGlobal()
            }
        }

        Row {
            visible: row.shown.length > 0 && (!row.capturing || row.pending !== "")
            spacing: Theme.space.xxs

            Repeater {
                model: row.shown

                delegate: Keycap {
                    required property string modelData

                    text: modelData
                }
            }
        }

        Rectangle {
            objectName: "captureField"
            visible: row.capturing && row.pending === ""
            Layout.preferredWidth: Theme.size.captureField
            Layout.preferredHeight: Theme.size.control
            radius: Theme.radius.sm
            color: Theme.colors.bgSunken
            border.width: Theme.size.stroke
            border.color: Theme.colors.accent

            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Recording a shortcut")
            Accessible.description: qsTr("Press keys or a mouse button…")

            Rectangle {
                anchors.fill: parent
                anchors.margins: -Theme.size.fieldGlow
                radius: parent.radius + Theme.size.fieldGlow
                color: "transparent"
                border.width: Theme.size.fieldGlow
                border.color: Theme.colors.accentSubtle
            }

            Rectangle {
                id: recording

                x: Theme.space.md
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.space.sm
                height: width
                radius: width / 2
                color: Theme.colors.accent
            }

            Text {
                anchors.left: recording.right
                anchors.leftMargin: Theme.space.sm
                anchors.right: cancelCapture.left
                anchors.rightMargin: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: qsTr("Press keys or a mouse button…")
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.label.size
            }

            Button {
                id: cancelCapture

                objectName: "cancelCapture"
                anchors.right: parent.right
                anchors.rightMargin: Theme.space.xs
                anchors.verticalCenter: parent.verticalCenter
                visible: row.capturing && row.pending === ""
                small: true
                tone: "ghost"
                iconName: "x"
                focusPolicy: Qt.NoFocus
                toolTip: qsTr("Cancel")
                Accessible.name: toolTip
                onClicked: row.finish()
            }
        }

        Button {
            visible: row.pending !== ""
            tone: "primary"
            small: true
            text: qsTr("Use here")
            onClicked: row.confirm()
        }

        Button {
            visible: row.pending !== ""
            tone: "ghost"
            small: true
            text: qsTr("Cancel")
            onClicked: row.finish()
        }

        Button {
            visible: !row.capturing
            tone: "ghost"
            small: true
            text: row.keys.length > 0 ? qsTr("Change") : qsTr("Set")
            Accessible.description: row.title
            onClicked: row.begin()
        }

        Button {
            visible: !row.capturing && row.keys.length > 0
            tone: "ghost"
            small: true
            iconName: "x"
            toolTip: qsTr("Remove the shortcut")
            Accessible.name: toolTip
            Accessible.description: row.title
            onClicked: Commands.setShortcut(row.commandId, "")
        }

        Button {
            visible: !row.capturing && row.custom
            tone: "ghost"
            small: true
            iconName: "rotate-ccw"
            toolTip: row.defaultText === "" ? qsTr("Restore the default (none)")
                                            : qsTr("Restore the default (%1)").arg(row.defaultText)
            Accessible.name: toolTip
            Accessible.description: row.title
            onClicked: row.restore()
        }
    }
}
