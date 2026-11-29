pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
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
    readonly property int inset: Theme.size.settingRowPaddingH
    readonly property string warning: taken.length > 0
                                        ? qsTr("Also used by “%1”. Using it here removes it there.").arg(taken.join("”, “"))
                                        : ""
    readonly property string message: warning !== "" ? warning
                                      : removed !== "" ? removed
                                      : !capturing && conflicted ? qsTr("Not in effect: another command uses these keys.")
                                                                 : ""
    readonly property bool globalEligible: GlobalHotkeys.eligible.indexOf(commandId) >= 0
    readonly property bool globalOn: globalEligible && GlobalHotkeys.globals.indexOf(commandId) >= 0
    readonly property string globalProblem: globalEligible ? (GlobalHotkeys.problems[commandId] ?? "") : ""
    readonly property string spokenTitle: shown.length > 0 ? qsTr("%1 · %2").arg(title).arg(shown.join(" "))
                                                          : qsTr("%1 · Not set").arg(title)

    Accessible.role: Accessible.Grouping
    Accessible.name: spokenTitle
    Accessible.description: message !== "" ? message : globalProblem

    function begin() {
        capturing = true
        capture.forceActiveFocus(Qt.OtherFocusReason)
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

    implicitWidth: inset + titleText.implicitWidth + Theme.space.lg + trailing.implicitWidth + inset
    implicitHeight: Math.max(Theme.size.shortcutRow, Math.max(texts.implicitHeight, trailing.implicitHeight)
                             + 2 * Theme.size.settingRowPaddingV)

    KeyCapture {
        id: capture

        objectName: "shortcutCapture"
        anchors.fill: parent
        enabled: row.capturing && row.pending === ""
        recordsMouse: true
        onCaptured: keys => row.take(keys)
        onCancelled: row.finish()
        onCleared: {
            row.finish()
            Commands.setShortcut(row.commandId, "")
        }
        onActiveFocusChanged: {
            if (!activeFocus && row.pending === "" && !escapeHint.activeFocus)
                row.capturing = false
        }
    }

    Rectangle {
        visible: row.divider
        width: row.width
        height: Theme.size.stroke
        color: Theme.glass.divider
    }

    Tile {
        id: tile

        x: row.inset
        anchors.verticalCenter: parent.verticalCenter
        small: true
        tone: "slate"
        iconName: Commands.icon(row.commandId)
    }

    Column {
        id: texts

        anchors.left: tile.right
        anchors.right: trailing.left
        anchors.leftMargin: Theme.space.lg
        anchors.rightMargin: Theme.space.lg
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.xxs

        Text {
            id: titleText

            width: parent.width
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: row.title
            color: Theme.colors.textPrimary
            font: Theme.type.rowTitle.font
        }

        Text {
            readonly property string message: row.message !== "" ? row.message : row.globalProblem

            visible: message !== ""
            width: parent.width
            textFormat: Text.PlainText
            text: message
            color: Theme.colors.warningText
            font: Theme.type.cap.font
            wrapMode: Text.Wrap
        }
    }

    RowLayout {
        id: trailing

        anchors.right: parent.right
        anchors.rightMargin: row.inset
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.sm

        Chip {
            objectName: "shortcutConflict"
            visible: (row.conflicted && !row.capturing) || row.taken.length > 0
            tone: "warn"
            iconName: "alert"
            text: row.taken.length > 0 ? qsTr("Conflicts with “%1”").arg(row.taken[0]) : qsTr("Conflict")
        }

        Checkbox {
            objectName: "globalShortcut"
            visible: row.globalEligible && !row.capturing && row.keys.length > 0
            checkState: row.globalOn ? Qt.Checked : Qt.Unchecked
            text: qsTr("Global")
            Accessible.description: row.title + " · " + qsTr("Works even when GameScrcpy is not in front.")
            onToggled: checked => GlobalHotkeys.setGlobal(row.commandId, checked)
        }

        Row {
            visible: row.shown.length > 0 && (!row.capturing || row.pending !== "")
            spacing: Theme.size.kbdRowGap

            Repeater {
                model: row.shown

                delegate: Keycap {
                    required property string modelData

                    text: modelData
                }
            }
        }

        FieldFrame {
            objectName: "captureField"
            visible: row.capturing && row.pending === ""
            Layout.preferredWidth: Theme.size.captureField
            Layout.preferredHeight: Theme.size.field
            focused: true

            Accessible.role: Accessible.StaticText
            Accessible.name: qsTr("Recording a shortcut")
            Accessible.description: qsTr("Press keys or a mouse button…")

            Rectangle {
                id: recording

                x: Theme.size.fieldPadding
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.recordDot
                height: width
                radius: width / 2
                color: Theme.colors.accent
            }

            Text {
                anchors.left: recording.right
                anchors.leftMargin: Theme.space.sm
                anchors.right: escapeHint.left
                anchors.rightMargin: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: qsTr("Press a new shortcut…")
                color: Theme.colors.textPrimary
                font: Theme.type.text13.font
            }

            T.AbstractButton {
                id: escapeHint

                objectName: "cancelCapture"
                anchors.right: parent.right
                anchors.rightMargin: Theme.size.fieldPadding
                anchors.verticalCenter: parent.verticalCenter
                activeFocusOnTab: true
                hoverEnabled: true
                implicitWidth: escapeText.implicitWidth
                implicitHeight: Theme.size.buttonTiny
                text: qsTr("Cancel")
                Accessible.role: Accessible.Button
                Accessible.name: text
                onClicked: row.finish()
                onActiveFocusChanged: {
                    if (!activeFocus && row.capturing && row.pending === "" && !capture.activeFocus)
                        row.capturing = false
                }
                Keys.onReturnPressed: escapeHint.click()
                Keys.onEnterPressed: escapeHint.click()

                contentItem: Item {
                    Text {
                        id: escapeText

                        anchors.centerIn: parent
                        textFormat: Text.PlainText
                        text: escapeHint.text
                        color: escapeHint.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }
                }

                background: Item {}

                FocusRing {
                    objectName: "cancelCaptureFocus"
                    visible: escapeHint.visualFocus
                    baseRadius: Theme.radius.sm
                }
            }
        }

        Button {
            visible: row.pending !== ""
            tone: "primary"
            tiny: true
            text: qsTr("Use here")
            onClicked: row.confirm()
        }

        Button {
            visible: row.pending !== ""
            tone: "ghost"
            tiny: true
            text: qsTr("Cancel")
            onClicked: row.finish()
        }

        Button {
            visible: !row.capturing
            tone: "ghost"
            tiny: true
            text: row.keys.length > 0 ? qsTr("Change") : qsTr("Set")
            Accessible.description: row.title
            onClicked: row.begin()
        }

        Button {
            visible: !row.capturing && row.keys.length > 0
            tone: "ghost"
            tiny: true
            iconName: "x"
            toolTip: qsTr("Remove the shortcut")
            Accessible.name: toolTip
            Accessible.description: row.title
            onClicked: Commands.setShortcut(row.commandId, "")
        }

        Button {
            visible: !row.capturing && row.custom
            tone: "ghost"
            tiny: true
            iconName: "reset"
            toolTip: row.defaultText === "" ? qsTr("Restore the default (none)")
                                            : qsTr("Restore the default (%1)").arg(row.defaultText)
            Accessible.name: toolTip
            Accessible.description: row.title
            onClicked: row.restore()
        }
    }
}
