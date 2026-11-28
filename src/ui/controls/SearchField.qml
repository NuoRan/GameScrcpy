pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.TextField {
    id: control

    function wipe(): bool {
        if (control.length === 0)
            return false
        control.clear()
        control.textEdited()
        return true
    }

    Keys.onEscapePressed: event => event.accepted = control.wipe()

    property string shortcut
    property bool dense: false
    property bool showFocus: false
    readonly property var shortcutKeys: control.shortcut === "" ? [] : control.shortcut.split("+")

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: control.dense ? Theme.size.fieldSmall : Theme.size.field
    leftPadding: Theme.size.fieldPadding + Theme.size.icon + Theme.space.sm
    rightPadding: Theme.size.fieldPadding + Math.max(clear.visible ? clear.width : 0,
                                                     hint.visible ? hint.width + Theme.space.sm : 0)
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    hoverEnabled: true
    opacity: enabled ? 1 : Theme.disabledOpacity

    color: Theme.colors.textPrimary
    placeholderTextColor: Theme.colors.textTertiary
    selectionColor: Theme.colors.accentLine
    selectedTextColor: Theme.colors.textPrimary
    font: control.dense ? Theme.type.small.font : Theme.type.text13.font

    Accessible.role: Accessible.EditableText
    Accessible.name: control.placeholderText
    Accessible.searchEdit: true

    background: FieldFrame {
        implicitWidth: Theme.size.fieldWidth
        focused: control.activeFocus || control.showFocus
        hovered: control.hovered
    }

    Icon {
        x: Theme.size.fieldPadding
        anchors.verticalCenter: parent.verticalCenter
        name: "search"
        color: Theme.colors.textTertiary
    }

    Text {
        x: control.leftPadding
        width: control.width - control.leftPadding - control.rightPadding
        height: control.height
        visible: control.length === 0 && control.preeditText === ""
        textFormat: Text.PlainText
        text: control.placeholderText
        font: control.font
        color: control.placeholderTextColor
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    Row {
        id: hint

        visible: control.shortcutKeys.length > 0 && control.length === 0 && !control.activeFocus
        anchors.right: parent.right
        anchors.rightMargin: Theme.size.fieldPadding - Theme.space.xs
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.size.kbdRowGap

        Repeater {
            model: control.shortcutKeys

            delegate: Keycap {
                required property string modelData

                text: modelData
            }
        }
    }

    Button {
        id: clear

        objectName: "clear"
        visible: control.length > 0
        anchors.right: parent.right
        anchors.rightMargin: Theme.space.xs
        anchors.verticalCenter: parent.verticalCenter
        tone: "ghost"
        tiny: true
        iconName: "x"
        description: qsTr("Clear")
        focusPolicy: Qt.NoFocus
        onClicked: {
            control.wipe()
            control.forceActiveFocus(Qt.MouseFocusReason)
        }
    }
}
